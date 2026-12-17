// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Resonators.

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/Resonators.hpp"

namespace {

using Resonators = magda::devices::faust::Resonators;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

void set(Resonators& r, int slot, float value) {
    const auto& info = r.slotInfo(slot);
    r.setParameterValue(slot, info.choices.empty()
                                  ? r.displayToNormalized(slot, value)
                                  : value / static_cast<float>(info.choices.size() - 1));
}

std::vector<float> ring(Resonators& r, int samples) {
    std::vector<float> out;
    juce::AudioBuffer<float> buffer(2, kBlock);
    for (int start = 0; start < samples; start += kBlock) {
        for (int i = 0; i < kBlock; ++i) {
            const float x = start + i == 0 ? 1.0f : 0.0f;
            buffer.setSample(0, i, x);
            buffer.setSample(1, i, x);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        r.process(block.context);
        for (int i = 0; i < kBlock; ++i)
            out.push_back(buffer.getSample(0, i));
    }
    return out;
}

std::unique_ptr<Resonators> make() {
    auto r = std::make_unique<Resonators>();
    r->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(*r, Resonators::kMixSlot, 1.0f);
    set(*r, Resonators::kChordSlot, 0.0f);  // Unison
    set(*r, Resonators::kSpreadSlot, 0.0f);
    return r;
}

float rms(const std::vector<float>& x, int from, int to) {
    double sum = 0.0;
    for (int i = from; i < to; ++i)
        sum += x[static_cast<size_t>(i)] * x[static_cast<size_t>(i)];
    return static_cast<float>(std::sqrt(sum / (to - from)));
}

}  // namespace

TEST_CASE("Resonators ring at Note", "[disableton][resonators]") {
    auto r = make();
    set(*r, Resonators::kNoteSlot, 57.0f);  // A3, 220 Hz
    const auto out = ring(*r, 24000);
    // The ring's period: the lag, between 100 and 400 samples, where it best matches itself.
    int bestLag = 0;
    double best = -1.0;
    for (int lag = 100; lag <= 400; ++lag) {
        double sum = 0.0;
        for (int i = 4800; i < 4800 + 9600; ++i)
            sum += out[static_cast<size_t>(i)] * out[static_cast<size_t>(i + lag)];
        if (sum > best) {
            best = sum;
            bestLag = lag;
        }
    }
    CHECK(std::abs(bestLag - 218) <= 2);  // 48000 / 220
}

TEST_CASE("Longer Decay rings longer, and it always dies away", "[disableton][resonators]") {
    auto shortRing = make();
    set(*shortRing, Resonators::kDecaySlot, 0.3f);
    auto longRing = make();
    set(*longRing, Resonators::kDecaySlot, 5.0f);
    const auto a = ring(*shortRing, 96000);
    const auto b = ring(*longRing, 96000);
    CHECK(rms(b, 48000, 72000) > 10.0f * rms(a, 48000, 72000));
    for (float x : b)
        REQUIRE(std::abs(x) < 4.0f);
    CHECK(rms(a, 72000, 96000) < 1.0e-4f);
}
