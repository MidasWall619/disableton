// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: Freeze and Vocoder.

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/spectral/SpectralTools.hpp"

namespace {

namespace spectral = magda::devices::spectral;
constexpr double kRate = 48000.0;
constexpr int kBlock = 512;

void set(spectral::SpectralTool& tool, int slot, float real) {
    tool.setParameterValue(slot, magda::sdk::realToNormalized(
                                     real, magda::sdk::domainOf(tool.parameterDescriptor(slot))));
}

/// RMS of the left output over @p blocks blocks; @p source(n) is the input at sample n and
/// @p key(n), when set, the sidechain.
template <typename Source>
float run(spectral::SpectralTool& tool, int blocks, Source&& source, int& n,
          float (*key)(int) = nullptr) {
    juce::AudioBuffer<float> audio(2, kBlock), side(1, kBlock);
    double sum = 0.0;
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < kBlock; ++i, ++n) {
            const float x = source(n);
            audio.setSample(0, i, x);
            audio.setSample(1, i, x);
            side.setSample(0, i, key != nullptr ? key(n) : 0.0f);
        }
        magda::test::DeviceTestBlock block(audio, kBlock);
        if (key != nullptr)
            block.setSidechain(side);
        tool.process(block.context);
        for (int i = 0; i < kBlock; ++i) {
            const float y = audio.getSample(0, i);
            REQUIRE(std::isfinite(y));
            sum += y * y;
        }
    }
    return static_cast<float>(std::sqrt(sum / (blocks * kBlock)));
}

float tone(int n) {
    return 0.3f * std::sin(2.0f * 3.14159265f * 440.0f * static_cast<float>(n) / 48000.0f);
}

float silence(int) {
    return 0.0f;
}

}  // namespace

TEST_CASE("Freeze holds the sound after the input stops", "[disableton][spectral]") {
    spectral::Freeze freeze;
    freeze.prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    int n = 0;
    run(freeze, 40, tone, n);
    set(freeze, spectral::Freeze::kFreeze, 1.0f);
    run(freeze, 10, silence, n);  // let the latency pass
    CHECK(run(freeze, 40, silence, n) > 0.05f);

    set(freeze, spectral::Freeze::kFreeze, 0.0f);
    run(freeze, 20, silence, n);
    CHECK(run(freeze, 20, silence, n) < 1.0e-3f);
}

TEST_CASE("Freeze at rest passes the sound, delayed", "[disableton][spectral]") {
    spectral::Freeze freeze;
    freeze.prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    int n = 0;
    run(freeze, 10, tone, n);
    const float level = run(freeze, 40, tone, n);
    CHECK(std::abs(level - 0.3f / std::sqrt(2.0f)) < 0.02f);
}

TEST_CASE("The Vocoder is silent without a voice and speaks with one", "[disableton][spectral]") {
    spectral::Vocoder vocoder;
    vocoder.prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    int n = 0;
    CHECK(run(vocoder, 40, silence, n) < 1.0e-3f);
    const float voiced = run(vocoder, 40, tone, n);
    CHECK(voiced > 0.01f);
}

TEST_CASE("The Vocoder follows the sidechain carrier", "[disableton][spectral]") {
    spectral::Vocoder vocoder;
    vocoder.prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(vocoder, spectral::Vocoder::kCarrier, 0.0f);
    set(vocoder, spectral::Vocoder::kUnvoiced, 0.0f);
    int n = 0;
    // No key routed: nothing to speak through.
    CHECK(run(vocoder, 40, tone, n) < 1.0e-3f);
    const float keyed = run(vocoder, 40, tone, n, [](int i) {
        return 0.3f * std::sin(2.0f * 3.14159265f * 300.0f * static_cast<float>(i) / 48000.0f) +
               0.2f * std::sin(2.0f * 3.14159265f * 450.0f * static_cast<float>(i) / 48000.0f);
    });
    CHECK(keyed > 0.005f);
}
