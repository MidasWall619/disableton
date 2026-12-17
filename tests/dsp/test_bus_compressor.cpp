// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Bus Compressor.

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/BusCompressor.hpp"

namespace {

using Bus = magda::devices::faust::BusCompressor;
using Core = magda::devices::faust::BusCompressorCore;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

void setReal(Bus& bus, int slot, float value) {
    bus.setParameterValue(slot, bus.displayToNormalized(slot, value));
}

void setChoice(Bus& bus, int slot, int choice) {
    const int count = static_cast<int>(bus.slotInfo(slot).choices.size());
    bus.setParameterValue(slot, static_cast<float>(choice) / static_cast<float>(count - 1));
}

/// Steady stereo sine at @p level for @p blocks; returns the last block's peak.
float run(Bus& bus, int blocks, float level, const float* keyLevel = nullptr) {
    juce::AudioBuffer<float> buffer(2, kBlock);
    juce::AudioBuffer<float> key(1, kBlock);
    float peak = 0.0f;
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < kBlock; ++i) {
            const float sample = level * std::sin(static_cast<float>(b * kBlock + i) * 0.05f);
            buffer.setSample(0, i, sample);
            buffer.setSample(1, i, sample);
            key.setSample(0, i, keyLevel ? *keyLevel : 0.0f);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        if (keyLevel != nullptr)
            block.setSidechain(key);
        bus.process(block.context);
        peak = 0.0f;
        for (int i = 0; i < kBlock; ++i)
            peak = std::max(peak, std::abs(buffer.getSample(0, i)));
    }
    return peak;
}

std::unique_ptr<Bus> makeBus() {
    auto bus = std::make_unique<Bus>();
    bus->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    return bus;
}

}  // namespace

TEST_CASE("The bus compressor's curve has a soft knee and its ratio above it",
          "[disableton][bus_compressor]") {
    CHECK(Core::reductionDb(-30.0f, -20.0f, 4.0f) == 0.0f);
    CHECK(std::abs(Core::reductionDb(-10.0f, -20.0f, 4.0f) - 7.5f) < 1.0e-4f);
    const float atThreshold = Core::reductionDb(-20.0f, -20.0f, 4.0f);
    CHECK(atThreshold > 0.0f);
    CHECK(atThreshold < 1.0f);
}

TEST_CASE("The Bus Compressor turns loud signals down and leaves quiet ones",
          "[disableton][bus_compressor]") {
    auto bus = makeBus();
    setReal(*bus, Bus::kThresholdSlot, -20.0f);
    setChoice(*bus, Bus::kRatioSlot, 3);        // 10:1
    const float quiet = run(*bus, 100, 0.05f);  // -26 dB
    CHECK(std::abs(quiet - 0.05f) < 0.002f);
    const float loud = run(*bus, 200, 0.9f);  // about -1 dB in, about 19 over
    CHECK(loud < 0.9f * std::pow(10.0f, -14.0f / 20.0f));
    CHECK(bus->getGainReductionDb() > 14.0f);
}

TEST_CASE("Range caps the Bus Compressor's gain reduction", "[disableton][bus_compressor]") {
    auto bus = makeBus();
    setReal(*bus, Bus::kThresholdSlot, -30.0f);
    setChoice(*bus, Bus::kRatioSlot, 3);
    setReal(*bus, Bus::kRangeSlot, 6.0f);
    run(*bus, 200, 0.9f);
    CHECK(bus->getGainReductionDb() <= 6.0f + 1.0e-3f);
    CHECK(bus->getGainReductionDb() > 5.5f);
}

TEST_CASE("Auto release lets a lone peak go faster than steady pressure",
          "[disableton][bus_compressor]") {
    const auto recoveryAfter = [](int loudBlocks) {
        auto bus = makeBus();
        setReal(*bus, Bus::kThresholdSlot, -20.0f);
        setChoice(*bus, Bus::kRatioSlot, 3);
        setChoice(*bus, Bus::kReleaseSlot, 6);  // Auto
        run(*bus, loudBlocks, 0.9f);
        run(*bus, 40, 0.01f);  // 213 ms of near silence
        return bus->getGainReductionDb();
    };
    const float afterPeak = recoveryAfter(4);        // 21 ms burst
    const float afterPressure = recoveryAfter(800);  // 4 s of steady compression
    CHECK(afterPeak < 1.0f);
    CHECK(afterPressure > 3.0f * std::max(afterPeak, 0.1f));
}

TEST_CASE("A sidechain key drives the Bus Compressor", "[disableton][bus_compressor]") {
    auto bus = makeBus();
    setReal(*bus, Bus::kThresholdSlot, -20.0f);
    setChoice(*bus, Bus::kRatioSlot, 3);
    const float loudKey = 0.9f;
    const float silentKey = 0.0f;
    const float ducked = run(*bus, 100, 0.05f, &loudKey);
    CHECK(ducked < 0.05f * 0.5f);
    auto other = makeBus();
    setReal(*other, Bus::kThresholdSlot, -20.0f);
    setChoice(*other, Bus::kRatioSlot, 3);
    const float untouched = run(*other, 100, 0.9f, &silentKey);
    CHECK(untouched > 0.85f);
}

TEST_CASE("The soft clip keeps peaks under full scale", "[disableton][bus_compressor]") {
    CHECK(Core::softClip(0.5f) == 0.5f);
    CHECK(Core::softClip(4.0f) <= 1.0f);
    CHECK(Core::softClip(-4.0f) >= -1.0f);
    CHECK(Core::softClip(0.9f) < 0.9f);
    auto bus = makeBus();
    setReal(*bus, Bus::kThresholdSlot, 0.0f);
    setReal(*bus, Bus::kMakeupSlot, 12.0f);
    setChoice(*bus, Bus::kSoftClipSlot, 1);
    CHECK(run(*bus, 50, 0.9f) <= 1.0f);
}
