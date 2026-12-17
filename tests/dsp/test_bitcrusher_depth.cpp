// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Bitcrusher's fractional clock, jitter, dither, pre filter and Warm curve.

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/Bitcrusher.hpp"

namespace {

using Crush = magda::devices::faust::Bitcrusher;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

std::vector<float> render(const std::vector<std::pair<int, float>>& settings, float frequency,
                          int blocks = 40) {
    Crush crush;
    crush.prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    for (const auto& [slot, value] : settings) {
        const auto& info = crush.slotInfo(slot);
        crush.setParameterValue(slot, info.choices.empty()
                                          ? crush.displayToNormalized(slot, value)
                                          : value / static_cast<float>(info.choices.size() - 1));
    }
    std::vector<float> out;
    juce::AudioBuffer<float> buffer(2, kBlock);
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < kBlock; ++i) {
            const float t = static_cast<float>(b * kBlock + i) / static_cast<float>(kRate);
            const float x = 0.5f * std::sin(2.0f * 3.14159265f * frequency * t);
            buffer.setSample(0, i, x);
            buffer.setSample(1, i, x);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        crush.process(block.context);
        for (int i = 0; i < kBlock; ++i)
            out.push_back(buffer.getSample(0, i));
    }
    return out;
}

float difference(const std::vector<float>& a, const std::vector<float>& b) {
    double sum = 0.0;
    for (size_t i = 0; i < a.size(); ++i)
        sum += std::abs(a[i] - b[i]);
    return static_cast<float>(sum / static_cast<double>(a.size()));
}

/// Energy of @p x at @p frequency, by correlation.
float energyAt(const std::vector<float>& x, float frequency) {
    double re = 0.0, im = 0.0;
    for (size_t n = 0; n < x.size(); ++n) {
        const double phase = 2.0 * 3.141592653589793 * frequency * static_cast<double>(n) / kRate;
        re += x[n] * std::cos(phase);
        im += x[n] * std::sin(phase);
    }
    return static_cast<float>(std::sqrt(re * re + im * im) / static_cast<double>(x.size()));
}

}  // namespace

TEST_CASE("Every Bitcrusher rate is its own, not rounded to a whole divisor",
          "[disableton][bitcrusher]") {
    // 48000 / 7000 and 48000 / 6500 both round down to a hold of 6 samples.
    const auto a = render({{Crush::kRateSlot, 7000.0f}, {Crush::kBitsSlot, 16.0f}}, 440.0f);
    const auto b = render({{Crush::kRateSlot, 6500.0f}, {Crush::kBitsSlot, 16.0f}}, 440.0f);
    CHECK(difference(a, b) > 1.0e-3f);
}

TEST_CASE("Jitter and dither change the Bitcrusher's output", "[disableton][bitcrusher]") {
    const std::vector<std::pair<int, float>> base{{Crush::kRateSlot, 8000.0f},
                                                  {Crush::kBitsSlot, 6.0f}};
    const auto plain = render(base, 440.0f);
    auto jittered = base;
    jittered.emplace_back(Crush::kJitterSlot, 1.0f);
    auto dithered = base;
    dithered.emplace_back(Crush::kDitherSlot, 1.0f);
    CHECK(difference(plain, render(jittered, 440.0f)) > 1.0e-3f);
    CHECK(difference(plain, render(dithered, 440.0f)) > 1.0e-3f);
}

TEST_CASE("The pre filter keeps a tone above the new Nyquist from aliasing down",
          "[disableton][bitcrusher]") {
    // 5 kHz held at 6 kHz folds to 1 kHz; filtered first, there is almost nothing to fold.
    const std::vector<std::pair<int, float>> base{{Crush::kRateSlot, 6000.0f},
                                                  {Crush::kBitsSlot, 16.0f}};
    auto filtered = base;
    filtered.emplace_back(Crush::kPreFilterSlot, 1.0f);
    const float aliased = energyAt(render(base, 5000.0f), 1000.0f);
    const float clean = energyAt(render(filtered, 5000.0f), 1000.0f);
    CHECK(aliased > 0.05f);
    CHECK(clean < aliased * 0.1f);
}

TEST_CASE("The Warm curve keeps quiet detail that linear steps lose", "[disableton][bitcrusher]") {
    // At 4 bits a quiet tone falls between linear steps; mu-law keeps steps near zero.
    const auto quiet = [](int curve) {
        return render({{Crush::kRateSlot, 48000.0f},
                       {Crush::kBitsSlot, 4.0f},
                       {Crush::kDriveSlot, 0.0f},
                       {Crush::kCurveSlot, static_cast<float>(curve)}},
                      440.0f);
    };
    // The input is 0.5 * sine; compare against it for error.
    const auto error = [](const std::vector<float>& out) {
        double sum = 0.0;
        for (size_t n = 0; n < out.size(); ++n) {
            const float t = static_cast<float>(n) / static_cast<float>(kRate);
            const float x = 0.5f * std::sin(2.0f * 3.14159265f * 440.0f * t);
            if (std::abs(x) < 0.05f)
                sum += std::abs(out[n] - x);
        }
        return sum;
    };
    CHECK(error(quiet(1)) < error(quiet(0)) * 0.7);
}
