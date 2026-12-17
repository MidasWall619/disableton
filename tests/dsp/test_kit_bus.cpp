// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Kit Bus and the anti-aliased shaper under it.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/KitBus.hpp"
#include "devices/faust/effects/Shaper.hpp"

namespace {

using KitBus = magda::devices::faust::KitBus;
using Shaper = magda::devices::faust::AdaaShaper;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

void set(KitBus& bus, int slot, float value) {
    const auto& info = bus.slotInfo(slot);
    bus.setParameterValue(slot, info.choices.empty()
                                    ? bus.displayToNormalized(slot, value)
                                    : value / static_cast<float>(info.choices.size() - 1));
}

std::unique_ptr<KitBus> make() {
    auto bus = std::make_unique<KitBus>();
    bus->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    return bus;
}

/// @p input through the bus, both sides, block by block; returns the left output.
std::vector<float> render(KitBus& bus, const std::vector<float>& input) {
    std::vector<float> out;
    juce::AudioBuffer<float> buffer(2, kBlock);
    for (size_t start = 0; start < input.size(); start += kBlock) {
        for (int i = 0; i < kBlock; ++i) {
            const float x = start + i < input.size() ? input[start + i] : 0.0f;
            buffer.setSample(0, i, x);
            buffer.setSample(1, i, x);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        bus.process(block.context);
        for (int i = 0; i < kBlock; ++i)
            out.push_back(buffer.getSample(0, i));
    }
    return out;
}

/// A kick-like hit: a 60 Hz sine falling over 80 ms, then silence, @p length samples.
std::vector<float> kick(int length) {
    std::vector<float> x(static_cast<size_t>(length), 0.0f);
    for (int i = 0; i < 4800 && i < length; ++i)
        x[static_cast<size_t>(i)] =
            0.8f * std::exp(-i / 1500.0f) * std::sin(2.0f * 3.14159265f * 60.0f * i / 48000.0f);
    return x;
}

float energy(const std::vector<float>& x, int from, int to) {
    double sum = 0.0;
    for (int i = from; i < to; ++i)
        sum += x[static_cast<size_t>(i)] * x[static_cast<size_t>(i)];
    return static_cast<float>(sum);
}

}  // namespace

TEST_CASE("The shaper follows its curve on slow signals", "[disableton][kit-bus]") {
    for (auto curve : {Shaper::Curve::Soft, Shaper::Curve::Warm, Shaper::Curve::Hard}) {
        Shaper shaper;
        shaper.setCurve(curve);
        shaper.reset();
        float x = 0.0f, y = 0.0f;
        for (int i = 0; i < 2000; ++i) {
            x = 3.0f * std::sin(i * 0.001f);
            y = shaper.process(x);
        }
        // Half a sample late at most: compare against the curve between the last two inputs.
        const float previous = 3.0f * std::sin(1998 * 0.001f);
        CHECK(y == Catch::Approx(shaper.shape(0.5f * (x + previous))).margin(2e-3));
        CHECK(std::abs(y) <= 1.0f + 1e-4f);
    }
}

TEST_CASE("Kit Bus at rest passes the sound through", "[disableton][kit-bus]") {
    auto bus = make();
    set(*bus, KitBus::kDriveSlot, 0.0f);
    const auto in = kick(9600);
    const auto out = render(*bus, in);
    for (size_t i = 0; i < in.size(); i += 37)
        CHECK(out[i] == Catch::Approx(in[i]).margin(1e-4));
}

TEST_CASE("Boom adds a low ring after each hit", "[disableton][kit-bus]") {
    auto plain = make();
    set(*plain, KitBus::kDriveSlot, 0.0f);
    auto boomy = make();
    set(*boomy, KitBus::kDriveSlot, 0.0f);
    set(*boomy, KitBus::kBoomSlot, 1.0f);
    set(*boomy, KitBus::kBoomDecaySlot, 0.7f);
    const auto in = kick(48000);
    const auto a = render(*plain, in);
    const auto b = render(*boomy, in);
    // After the hit has died, the boomy one still rings.
    CHECK(energy(b, 9600, 24000) > 10.0f * energy(a, 9600, 24000) + 1e-3f);
    for (float x : b)
        REQUIRE(std::isfinite(x));
}

TEST_CASE("Transients sharpen or soften the attack", "[disableton][kit-bus]") {
    std::vector<float> hits(24000, 0.0f);
    for (int i = 0; i < 24000; ++i)
        hits[static_cast<size_t>(i)] = 0.3f * std::sin(2.0f * 3.14159265f * 200.0f * i / 48000.0f);
    const auto attackEnergy = [&](float transients) {
        auto bus = make();
        set(*bus, KitBus::kDriveSlot, 0.0f);
        set(*bus, KitBus::kTransientsSlot, transients);
        const auto out = render(*bus, hits);
        return energy(out, 0, 480) / energy(out, 12000, 12480);
    };
    CHECK(attackEnergy(1.0f) > attackEnergy(0.0f) * 1.5f);
    CHECK(attackEnergy(-1.0f) < attackEnergy(0.0f) * 0.7f);
}

TEST_CASE("Drive stays bounded however hard it is pushed", "[disableton][kit-bus]") {
    auto bus = make();
    set(*bus, KitBus::kDriveSlot, 1.0f);
    set(*bus, KitBus::kCrunchSlot, 2.0f);
    set(*bus, KitBus::kCompressSlot, 1.0f);
    const auto out = render(*bus, kick(9600));
    for (float x : out) {
        REQUIRE(std::isfinite(x));
        REQUIRE(std::abs(x) <= 4.0f);
    }
}
