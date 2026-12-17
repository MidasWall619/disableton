// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Repeater.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/Repeater.hpp"

namespace {

using Repeater = magda::devices::faust::Repeater;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

class FixedTempo final : public magda::sdk::TempoMap {
  public:
    double beatsAtSeconds(double seconds) const override {
        return seconds * 2.0;  // 120 BPM
    }
    double bpmAtSeconds(double) const override {
        return 120.0;
    }
};

void set(Repeater& r, int slot, float value) {
    const auto& info = r.slotInfo(slot);
    r.setParameterValue(slot, info.choices.empty()
                                  ? r.displayToNormalized(slot, value)
                                  : value / static_cast<float>(info.choices.size() - 1));
}

/// A ramp that rises by one every sample, so any output sample names the input it came from.
std::vector<float> render(Repeater& r, int samples) {
    FixedTempo tempo;
    std::vector<float> out;
    juce::AudioBuffer<float> buffer(2, kBlock);
    for (int start = 0; start < samples; start += kBlock) {
        for (int i = 0; i < kBlock; ++i) {
            buffer.setSample(0, i, static_cast<float>(start + i));
            buffer.setSample(1, i, static_cast<float>(start + i));
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        block.context.tempoMap = &tempo;
        block.context.isPlaying = true;
        block.context.timelineStartSeconds = start / kRate;
        r.process(block.context);
        for (int i = 0; i < kBlock; ++i)
            out.push_back(buffer.getSample(0, i));
    }
    return out;
}

}  // namespace

TEST_CASE("The Repeater repeats a grid-long slice at its offset", "[disableton][repeater]") {
    auto r = std::make_unique<Repeater>();
    r->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    // At 120 BPM a beat is 24000 samples: Interval 1 Bar (96000), Offset 8 16ths (beat 2 =
    // 48000), Grid 1/16 (6000 samples), Gate 4 16ths (24000 samples). Insert mode.
    const auto out = render(*r, 96000 + 48000 + 30000);
    const int start = 96000 + 48000;
    // Mid-way through the third repeat the output is the slice's sample, not the live ramp.
    const int at = start + 2 * 6000 + 3000;
    CHECK(out[static_cast<size_t>(at)] == Catch::Approx(start + 3000).margin(2.0));
    // Before the first hit, the sound passes untouched.
    CHECK(out[50000] == Catch::Approx(50000.0f));
    // After the gate, live again.
    CHECK(out[static_cast<size_t>(start + 24000 + 2000)] ==
          Catch::Approx(start + 24000 + 2000).margin(1.0));
}

TEST_CASE("Chance zero never repeats; Hold repeats at once", "[disableton][repeater]") {
    auto r = std::make_unique<Repeater>();
    r->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(*r, Repeater::kChanceSlot, 0.0f);
    auto out = render(*r, 200000);
    for (size_t i = 0; i < out.size(); i += 101)
        REQUIRE(out[i] == Catch::Approx(static_cast<float>(i)));

    auto held = std::make_unique<Repeater>();
    held->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(*held, Repeater::kChanceSlot, 0.0f);
    set(*held, Repeater::kHoldSlot, 1.0f);
    out = render(*held, 30000);
    // Held from the first sample: the second repeat plays the first slice again.
    CHECK(out[6000 + 3000] == Catch::Approx(3000.0f).margin(2.0));
}

TEST_CASE("Gate mode is silent between repeats", "[disableton][repeater]") {
    auto r = std::make_unique<Repeater>();
    r->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(*r, Repeater::kModeSlot, 2.0f);
    const auto out = render(*r, 60000);
    CHECK(out[30000] == Catch::Approx(0.0f).margin(1e-3));
}
