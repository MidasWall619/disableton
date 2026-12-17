// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Looper.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/Looper.hpp"

namespace {

using Looper = magda::devices::faust::Looper;
using State = Looper::State;
constexpr double kRate = 48000.0;
constexpr int kBlock = 480;

void set(Looper& looper, int slot, float value) {
    const auto& info = looper.slotInfo(slot);
    looper.setParameterValue(slot, info.choices.empty()
                                       ? looper.displayToNormalized(slot, value)
                                       : value / static_cast<float>(info.choices.size() - 1));
}

void setState(Looper& looper, State state) {
    set(looper, Looper::kStateSlot, static_cast<float>(state));
}

/// @p blocks blocks of a constant @p level in; returns the left output.
std::vector<float> run(Looper& looper, int blocks, float level) {
    std::vector<float> out;
    juce::AudioBuffer<float> buffer(2, kBlock);
    for (int b = 0; b < blocks; ++b) {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < kBlock; ++i)
                buffer.setSample(c, i, level);
        magda::test::DeviceTestBlock block(buffer, kBlock);
        looper.process(block.context);
        for (int i = 0; i < kBlock; ++i)
            out.push_back(buffer.getSample(0, i));
    }
    return out;
}

std::unique_ptr<Looper> make() {
    auto looper = std::make_unique<Looper>();
    looper->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    return looper;
}

}  // namespace

TEST_CASE("The Looper records a free loop and plays it round", "[disableton][looper]") {
    auto looper = make();
    setState(*looper, State::Record);
    run(*looper, 10, 0.5f);  // 100 ms of 0.5
    setState(*looper, State::Play);
    CHECK(looper->loopSeconds() == Catch::Approx(0.1f).margin(1e-3));
    // Silence in: the loop alone comes out, round and round.
    const auto out = run(*looper, 30, 0.0f);
    CHECK(out[2400] == Catch::Approx(0.5f).margin(0.02));
    CHECK(out[4800 * 2 + 2400] == Catch::Approx(0.5f).margin(0.02));
}

TEST_CASE("Overdub layers, Stop rests, Clear empties", "[disableton][looper]") {
    auto looper = make();
    setState(*looper, State::Record);
    run(*looper, 10, 0.25f);
    setState(*looper, State::Overdub);
    run(*looper, 10, 0.25f);  // one pass on top
    setState(*looper, State::Play);
    auto out = run(*looper, 10, 0.0f);
    CHECK(out[2400] == Catch::Approx(0.5f).margin(0.02));

    setState(*looper, State::Stop);
    out = run(*looper, 10, 0.0f);
    CHECK(std::abs(out[4000]) < 1e-3f);

    setState(*looper, State::Clear);
    run(*looper, 1, 0.0f);
    CHECK(looper->loopSeconds() == 0.0f);
}

TEST_CASE("A set Length ends the first pass by itself", "[disableton][looper]") {
    auto looper = make();
    set(*looper, Looper::kLengthSlot, 1.0f);  // 1 bar at 120 BPM: 2 s
    setState(*looper, State::Record);
    run(*looper, 300, 0.1f);  // 3 s
    CHECK(looper->loopSeconds() == Catch::Approx(2.0f).margin(0.01));
}

TEST_CASE("Mute keeps the input out; the loop still plays", "[disableton][looper]") {
    auto looper = make();
    setState(*looper, State::Record);
    run(*looper, 10, 0.5f);
    setState(*looper, State::Play);
    set(*looper, Looper::kInputSlot, 1.0f);
    const auto out = run(*looper, 10, 0.3f);
    CHECK(out[2400] == Catch::Approx(0.5f).margin(0.02));
}
