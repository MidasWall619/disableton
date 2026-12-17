// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Gate's sidechain key, Hold, Flip and Key Filter.

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/GateExpander.hpp"

namespace {

using Gate = magda::devices::faust::GateExpander;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

void set(Gate& gate, int slot, float value) {
    const auto& info = gate.slotInfo(slot);
    gate.setParameterValue(slot, info.choices.empty()
                                     ? gate.displayToNormalized(slot, value)
                                     : value / static_cast<float>(info.choices.size() - 1));
}

std::unique_ptr<Gate> make() {
    auto gate = std::make_unique<Gate>();
    gate->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(*gate, Gate::kThresholdSlot, -30.0f);
    set(*gate, Gate::kRatioSlot, 50.0f);
    set(*gate, Gate::kRangeSlot, 80.0f);
    set(*gate, Gate::kAttackSlot, 0.1f);
    set(*gate, Gate::kReleaseSlot, 5.0f);
    return gate;
}

/// RMS of the left output over @p blocks blocks of a 1 kHz tone at @p level, keyed by a 1 kHz
/// tone at @p keyLevel when @p keyed.
float run(Gate& gate, int blocks, float level, bool keyed = false, float keyLevel = 0.0f) {
    juce::AudioBuffer<float> audio(2, kBlock), key(1, kBlock);
    static int phase = 0;
    double sum = 0.0;
    int count = 0;
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < kBlock; ++i, ++phase) {
            const float s = std::sin(2.0f * 3.14159265f * 1000.0f * phase / kRate);
            audio.setSample(0, i, level * s);
            audio.setSample(1, i, level * s);
            key.setSample(0, i, keyLevel * s);
        }
        magda::test::DeviceTestBlock block(audio, kBlock);
        if (keyed)
            block.setSidechain(key);
        gate.process(block.context);
        if (b >= blocks / 2)
            for (int i = 0; i < kBlock; ++i, ++count)
                sum += audio.getSample(0, i) * audio.getSample(0, i);
    }
    return static_cast<float>(std::sqrt(sum / std::max(1, count)));
}

}  // namespace

TEST_CASE("The Gate closes on a quiet input and opens on a loud one", "[disableton][gate]") {
    auto gate = make();
    CHECK(run(*gate, 40, 0.001f) < 1.0e-5f);
    CHECK(run(*gate, 40, 0.5f) > 0.3f);
}

TEST_CASE("A sidechain key opens the Gate, not the input's own level", "[disableton][gate]") {
    auto gate = make();
    // Loud input, silent key: shut.
    CHECK(run(*gate, 40, 0.5f, true, 0.0f) < 0.01f);
    // Quiet-ish input, loud key: open.
    CHECK(run(*gate, 40, 0.01f, true, 0.5f) > 0.006f);
}

TEST_CASE("Flip ducks above the threshold instead", "[disableton][gate]") {
    auto gate = make();
    set(*gate, Gate::kFlipSlot, 1.0f);
    CHECK(run(*gate, 40, 0.5f) < 0.01f);
    CHECK(run(*gate, 40, 0.001f) > 0.0006f);
}

TEST_CASE("Hold keeps the Gate open after the level falls", "[disableton][gate]") {
    auto gate = make();
    set(*gate, Gate::kHoldSlot, 200.0f);
    run(*gate, 20, 0.5f);
    // 20 blocks of 256 is about 107 ms: inside the hold, the quiet tone still passes.
    CHECK(run(*gate, 20, 0.001f) > 0.0005f);
    // Long after it, shut.
    run(*gate, 100, 0.001f);
    CHECK(run(*gate, 20, 0.001f) < 1.0e-5f);
}

TEST_CASE("Key Filter makes the Gate deaf to lows", "[disableton][gate]") {
    auto gate = make();
    set(*gate, Gate::kKeyFilterSlot, 2000.0f);
    // 1 kHz at -30 dB key level sits under the 2 kHz filter's stopband: about -36 dB, shut.
    CHECK(run(*gate, 40, 0.05f) < 0.01f);
}
