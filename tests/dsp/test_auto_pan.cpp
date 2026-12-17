// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Auto Pan.

#include <algorithm>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/AutoPan.hpp"

namespace {

using AutoPan = magda::devices::faust::AutoPan;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

void set(AutoPan& pan, int slot, float value) {
    const auto& info = pan.slotInfo(slot);
    pan.setParameterValue(slot, info.choices.empty()
                                    ? pan.displayToNormalized(slot, value)
                                    : value / static_cast<float>(info.choices.size() - 1));
}

struct Stereo {
    std::vector<float> left, right;
};

/// Steady ones on both sides through the device: what comes out is each side's gain.
Stereo render(AutoPan& pan, int samples) {
    Stereo out;
    juce::AudioBuffer<float> buffer(2, kBlock);
    for (int start = 0; start < samples; start += kBlock) {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < kBlock; ++i)
                buffer.setSample(c, i, 1.0f);
        magda::test::DeviceTestBlock block(buffer, kBlock);
        pan.process(block.context);
        for (int i = 0; i < kBlock; ++i) {
            out.left.push_back(buffer.getSample(0, i));
            out.right.push_back(buffer.getSample(1, i));
        }
    }
    return out;
}

std::unique_ptr<AutoPan> make() {
    auto pan = std::make_unique<AutoPan>();
    pan->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    set(*pan, AutoPan::kSyncSlot, 0.0f);
    set(*pan, AutoPan::kRateSlot, 2.0f);
    set(*pan, AutoPan::kAmountSlot, 1.0f);
    set(*pan, AutoPan::kSmoothSlot, 0.0f);
    return pan;
}

}  // namespace

TEST_CASE("Auto Pan's pan law keeps the power of the two sides", "[disableton][auto-pan]") {
    using Mode = AutoPan::Mode;
    for (float lfo : {-1.0f, -0.5f, 0.0f, 0.3f, 1.0f}) {
        const float l = AutoPan::sideGain(Mode::Pan, 1.0f, lfo);
        const float r = AutoPan::sideGain(Mode::Pan, 1.0f, -lfo);
        CHECK(l * l + r * r == Catch::Approx(1.0f).margin(1e-4));
    }
    CHECK(AutoPan::sideGain(Mode::Tremolo, 1.0f, -1.0f) == Catch::Approx(0.0f));
    CHECK(AutoPan::sideGain(Mode::Tremolo, 0.0f, -1.0f) == Catch::Approx(1.0f));
}

TEST_CASE("Auto Pan moves the sides opposite ways, at its rate", "[disableton][auto-pan]") {
    auto pan = make();
    const auto out = render(*pan, 48000);  // two cycles at 2 Hz
    float maxL = 0.0f, minL = 1.0f;
    double correlation = 0.0;
    for (size_t i = 0; i < out.left.size(); ++i) {
        maxL = std::max(maxL, out.left[i]);
        minL = std::min(minL, out.left[i]);
        correlation += (out.left[i] - 0.7) * (out.right[i] - 0.7);
    }
    CHECK(maxL > 0.98f);
    CHECK(minL < 0.05f);
    CHECK(correlation < 0.0);  // when one side rises, the other falls
    // A quarter cycle in (125 ms) the sine peaks: left up, right down.
    CHECK(out.left[6000] > 0.95f);
    CHECK(out.right[6000] < 0.1f);
}

TEST_CASE("Tremolo moves both sides together", "[disableton][auto-pan]") {
    auto pan = make();
    set(*pan, AutoPan::kModeSlot, 1.0f);
    const auto out = render(*pan, 24000);
    for (size_t i = 0; i < out.left.size(); i += 97)
        CHECK(out.left[i] == Catch::Approx(out.right[i]).margin(1e-5));
}

TEST_CASE("Auto Pan at zero amount leaves the sound alone", "[disableton][auto-pan]") {
    auto pan = make();
    set(*pan, AutoPan::kAmountSlot, 0.0f);
    const auto out = render(*pan, 4096);
    for (size_t i = 0; i < out.left.size(); i += 31) {
        CHECK(out.left[i] == Catch::Approx(1.0f).margin(1e-4));
        CHECK(out.right[i] == Catch::Approx(1.0f).margin(1e-4));
    }
}
