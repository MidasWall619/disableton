// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Overdrive.

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/Overdrive.hpp"

namespace {

using Overdrive = magda::devices::faust::Overdrive;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

void set(Overdrive& od, int slot, float value) {
    const auto& info = od.slotInfo(slot);
    od.setParameterValue(slot, info.choices.empty()
                                   ? od.displayToNormalized(slot, value)
                                   : value / static_cast<float>(info.choices.size() - 1));
}

/// A sine at @p hz through the Overdrive for half a second; the second half of the left side.
std::vector<float> render(Overdrive& od, float hz, float level) {
    std::vector<float> out;
    juce::AudioBuffer<float> buffer(2, kBlock);
    int n = 0;
    for (int b = 0; b < 94; ++b) {
        for (int i = 0; i < kBlock; ++i, ++n) {
            const float x =
                level * std::sin(2.0f * 3.14159265f * hz * n / static_cast<float>(kRate));
            buffer.setSample(0, i, x);
            buffer.setSample(1, i, x);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        od.process(block.context);
        if (b >= 47)
            for (int i = 0; i < kBlock; ++i)
                out.push_back(buffer.getSample(0, i));
    }
    return out;
}

/// Amplitude of the @p hz component, by correlation.
float component(const std::vector<float>& x, float hz) {
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < x.size(); ++i) {
        const double p = 2.0 * 3.14159265358979 * hz * static_cast<double>(i) / kRate;
        re += x[i] * std::cos(p);
        im += x[i] * std::sin(p);
    }
    return static_cast<float>(2.0 * std::sqrt(re * re + im * im) / static_cast<double>(x.size()));
}

std::unique_ptr<Overdrive> make() {
    auto od = std::make_unique<Overdrive>();
    od->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(*od, Overdrive::kToneSlot, 16000.0f);
    return od;
}

}  // namespace

TEST_CASE("Overdrive adds harmonics as Drive rises", "[disableton][overdrive]") {
    auto clean = make();
    set(*clean, Overdrive::kDriveSlot, 0.0f);
    auto dirty = make();
    set(*dirty, Overdrive::kDriveSlot, 1.0f);
    const auto a = render(*clean, 375.0f, 0.1f);
    const auto b = render(*dirty, 375.0f, 0.1f);
    const float thirdA = component(a, 1125.0f) / component(a, 375.0f);
    const float thirdB = component(b, 1125.0f) / component(b, 375.0f);
    CHECK(thirdB > 3.0f * thirdA);
    for (float x : b)
        REQUIRE(std::abs(x) <= 1.0f);
}

TEST_CASE("Warm adds even harmonics, Soft hardly any", "[disableton][overdrive]") {
    auto soft = make();
    set(*soft, Overdrive::kShapeSlot, 0.0f);
    auto warm = make();
    set(*warm, Overdrive::kShapeSlot, 1.0f);
    const auto a = render(*soft, 375.0f, 0.3f);
    const auto b = render(*warm, 375.0f, 0.3f);
    CHECK(component(b, 750.0f) > 5.0f * component(a, 750.0f) + 1e-4f);
}

TEST_CASE("Tight keeps the lows out of the clipper", "[disableton][overdrive]") {
    auto loose = make();
    set(*loose, Overdrive::kTightSlot, 20.0f);
    auto tight = make();
    set(*tight, Overdrive::kTightSlot, 1000.0f);
    const float a = component(render(*loose, 60.0f, 0.3f), 60.0f);
    const float b = component(render(*tight, 60.0f, 0.3f), 60.0f);
    CHECK(b < 0.5f * a);
}
