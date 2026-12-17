// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Echo.

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/Echo.hpp"

namespace {

using Echo = magda::devices::faust::Echo;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

class FixedTempo final : public magda::sdk::TempoMap {
  public:
    explicit FixedTempo(double bpm) : bpm_(bpm) {}
    double beatsAtSeconds(double seconds) const override {
        return seconds * bpm_ / 60.0;
    }
    double bpmAtSeconds(double) const override {
        return bpm_;
    }

  private:
    double bpm_;
};

void set(Echo& echo, int slot, float value) {
    const auto& info = echo.slotInfo(slot);
    echo.setParameterValue(slot, info.choices.empty()
                                     ? echo.displayToNormalized(slot, value)
                                     : value / static_cast<float>(info.choices.size() - 1));
}

std::unique_ptr<Echo> makeEcho() {
    auto echo = std::make_unique<Echo>();
    echo->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(*echo, Echo::kMixSlot, 1.0f);
    set(*echo, Echo::kLowCutSlot, 20.0f);
    set(*echo, Echo::kHighCutSlot, 20000.0f);
    return echo;
}

struct Stereo {
    std::vector<float> left, right;
};

/// An impulse on the left (and the right unless @p leftOnly), then silence.
Stereo render(Echo& echo, int samples, bool leftOnly = false,
              const magda::sdk::TempoMap* tempo = nullptr) {
    Stereo out;
    juce::AudioBuffer<float> buffer(2, kBlock);
    for (int start = 0; start < samples; start += kBlock) {
        for (int i = 0; i < kBlock; ++i) {
            const float x = start + i == 0 ? 1.0f : 0.0f;
            buffer.setSample(0, i, x);
            buffer.setSample(1, i, leftOnly ? 0.0f : x);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        block.context.tempoMap = tempo;
        echo.process(block.context);
        for (int i = 0; i < kBlock; ++i) {
            out.left.push_back(buffer.getSample(0, i));
            out.right.push_back(buffer.getSample(1, i));
        }
    }
    return out;
}

int peakIndex(const std::vector<float>& x, int from, int to) {
    int best = from;
    for (int i = from; i < to; ++i)
        if (std::abs(x[static_cast<size_t>(i)]) > std::abs(x[static_cast<size_t>(best)]))
            best = i;
    return best;
}

}  // namespace

TEST_CASE("The Echo repeats after its time, each repeat quieter", "[disableton][echo]") {
    auto echo = makeEcho();
    set(*echo, Echo::kSyncSlot, 0.0f);
    set(*echo, Echo::kTimeLeftSlot, 100.0f);
    set(*echo, Echo::kFeedbackSlot, 0.5f);
    const auto out = render(*echo, 20000);
    const int first = peakIndex(out.left, 2400, 7200);
    const int second = peakIndex(out.left, 7200, 12000);
    CHECK(std::abs(first - 4800) <= 2);
    CHECK(std::abs(second - 9600) <= 2);

    // Levels, with a 1 kHz burst the loop's filters pass untouched.
    auto toned = makeEcho();
    set(*toned, Echo::kSyncSlot, 0.0f);
    set(*toned, Echo::kTimeLeftSlot, 100.0f);
    set(*toned, Echo::kFeedbackSlot, 0.5f);
    std::vector<float> left;
    juce::AudioBuffer<float> buffer(2, kBlock);
    for (int start = 0; start < 12000; start += kBlock) {
        for (int i = 0; i < kBlock; ++i) {
            const int n = start + i;
            const float x = n < 480 ? std::sin(2.0f * 3.14159265f * 1000.0f * n / 48000.0f) : 0.0f;
            buffer.setSample(0, i, x);
            buffer.setSample(1, i, x);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        toned->process(block.context);
        for (int i = 0; i < kBlock; ++i)
            left.push_back(buffer.getSample(0, i));
    }
    const auto level = [&left](int from) {
        double sum = 0.0;
        for (int i = from + 48; i < from + 432; ++i)
            sum += static_cast<double>(left[static_cast<size_t>(i)]) * left[static_cast<size_t>(i)];
        return std::sqrt(sum);
    };
    CHECK(std::abs(level(9600) / level(4800) - 0.5) < 0.03);
}

TEST_CASE("Synced, the Echo's time follows the song's tempo", "[disableton][echo]") {
    auto echo = makeEcho();
    set(*echo, Echo::kDivisionLeftSlot, 8.0f);  // 1/4
    set(*echo, Echo::kFeedbackSlot, 0.0f);
    FixedTempo tempo(120.0);
    render(*echo, kBlock, false, &tempo);  // learn the tempo
    echo->reset();
    const auto out = render(*echo, 30000, false, &tempo);
    CHECK(std::abs(peakIndex(out.left, 12000, 30000) - 24000) <= 2);  // half a second
}

TEST_CASE("Ping pong alternates sides", "[disableton][echo]") {
    auto echo = makeEcho();
    set(*echo, Echo::kSyncSlot, 0.0f);
    set(*echo, Echo::kTimeLeftSlot, 50.0f);
    set(*echo, Echo::kModeSlot, 1.0f);
    set(*echo, Echo::kFeedbackSlot, 0.7f);
    const auto out = render(*echo, 12000, true);
    // 50 ms is 2400 samples: left at 2400, right at 4800, left at 7200.
    CHECK(std::abs(out.left[2400]) > 0.3f);
    CHECK(std::abs(out.right[2400]) < 0.01f);
    CHECK(std::abs(out.right[4800]) > 0.2f);
    CHECK(std::abs(out.left[4800]) < 0.01f);
    CHECK(std::abs(out.left[7200]) > 0.1f);
}

TEST_CASE("Freeze holds the Echo's loop", "[disableton][echo]") {
    auto echo = makeEcho();
    set(*echo, Echo::kSyncSlot, 0.0f);
    set(*echo, Echo::kTimeLeftSlot, 100.0f);
    set(*echo, Echo::kFeedbackSlot, 0.5f);
    set(*echo, Echo::kFreezeSlot, 1.0f);
    const auto out = render(*echo, 48000);
    // With freeze on from the start, the impulse never enters; nothing should ring.
    float most = 0.0f;
    for (float v : out.left)
        most = std::max(most, std::abs(v));
    CHECK(most < 1.0e-6f);

    auto held = makeEcho();
    set(*held, Echo::kSyncSlot, 0.0f);
    set(*held, Echo::kTimeLeftSlot, 100.0f);
    set(*held, Echo::kFeedbackSlot, 0.5f);
    render(*held, 2048);  // the impulse is in the loop
    set(*held, Echo::kFreezeSlot, 1.0f);
    juce::AudioBuffer<float> buffer(2, kBlock);
    std::vector<float> peaks;
    for (int b = 0; b < 400; ++b) {
        for (int i = 0; i < kBlock; ++i) {
            buffer.setSample(0, i, 0.0f);
            buffer.setSample(1, i, 0.0f);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        held->process(block.context);
        float peak = 0.0f;
        for (int i = 0; i < kBlock; ++i)
            peak = std::max(peak, std::abs(buffer.getSample(0, i)));
        peaks.push_back(peak);
    }
    const float early = *std::max_element(peaks.begin() + 20, peaks.begin() + 60);
    const float late = *std::max_element(peaks.end() - 40, peaks.end());
    CHECK(early > 0.1f);
    CHECK(late > early * 0.8f);
}

TEST_CASE("The high cut darkens each repeat", "[disableton][echo]") {
    const auto sharpness = [](float highCut) {
        auto echo = makeEcho();
        set(*echo, Echo::kSyncSlot, 0.0f);
        set(*echo, Echo::kTimeLeftSlot, 100.0f);
        set(*echo, Echo::kFeedbackSlot, 0.9f);
        set(*echo, Echo::kHighCutSlot, highCut);
        const auto out = render(*echo, 20000);
        return std::abs(out.left[static_cast<size_t>(peakIndex(out.left, 14000, 15000))]);
    };
    // A dark loop spreads the third repeat's click out, lowering its peak.
    CHECK(sharpness(1000.0f) < sharpness(20000.0f) * 0.5f);
}
