// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Tuner's pitch detection.

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/Tuner.hpp"

namespace {

using Tuner = magda::devices::faust::Tuner;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

/// A sawtooth-ish tone (rich in harmonics, like a real instrument) at @p hz through the Tuner.
float detected(float hz) {
    Tuner tuner;
    tuner.prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    juce::AudioBuffer<float> buffer(2, kBlock);
    double phase = 0.0;
    for (int b = 0; b < 60; ++b) {
        for (int i = 0; i < kBlock; ++i) {
            float x = 0.0f;
            for (int h = 1; h <= 6; ++h)
                x += 0.3f / h * static_cast<float>(std::sin(2.0 * 3.141592653589793 * h * phase));
            phase += hz / kRate;
            buffer.setSample(0, i, x);
            buffer.setSample(1, i, x);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        tuner.process(block.context);
    }
    return tuner.pitchHz();
}

float cents(float measured, float truth) {
    return 1200.0f * std::log2(measured / truth);
}

}  // namespace

TEST_CASE("The Tuner reads pitches within a few cents", "[disableton][tuner]") {
    for (float hz : {41.2f, 82.4f, 110.0f, 196.0f, 440.0f, 659.3f, 1046.5f}) {
        INFO(hz);
        const float measured = detected(hz);
        REQUIRE(measured > 0.0f);
        CHECK(std::abs(cents(measured, hz)) < 5.0f);
    }
}

TEST_CASE("The Tuner reads nothing from silence", "[disableton][tuner]") {
    CHECK(detected(0.0f) == 0.0f);
}
