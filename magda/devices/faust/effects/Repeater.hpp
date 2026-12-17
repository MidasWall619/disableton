// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a tempo-synced beat repeater of our own, native, no Faust engine.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"

namespace magda::devices::faust {

/**
 * @brief Catches a slice of the beat and stutters it, in time with the song.
 *
 * Every Interval, Offset sixteenths in, it rolls Chance: on a hit it repeats the Grid-long slice
 * that starts there for Gate sixteenths, each repeat quieter by Decay. Variation sometimes picks
 * a finer grid for a hit. Hold repeats for as long as it is on. Mix plays the repeats over the
 * sound, Insert in place of it while they run, Gate alone.
 */
class Repeater : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_repeater";

    Repeater();

    static constexpr int kIntervalSlot = 0;
    static constexpr int kOffsetSlot = 1;
    static constexpr int kGridSlot = 2;
    static constexpr int kGateSlot = 3;
    static constexpr int kChanceSlot = 4;
    static constexpr int kVariationSlot = 5;
    static constexpr int kDecaySlot = 6;
    static constexpr int kModeSlot = 7;
    static constexpr int kHoldSlot = 8;
    static constexpr int kVolumeSlot = 9;
    static constexpr int kHostSlotCount = 10;

    enum class Mode { Mix, Insert, Gate };

    static constexpr std::array<double, 5> kIntervalBeats{1.0, 2.0, 4.0, 8.0, 16.0};
    static constexpr std::array<double, 8> kGridBeats{0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0,
                                                      0.5,   2.0 / 3.0, 1.0,  2.0};

    /// True while a repeat runs, for a light on the faceplate.
    bool repeating() const {
        return repeatingFlag_.load(std::memory_order_relaxed);
    }

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Repeater";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_repeater_";
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;
    float real(int slot) const;
    float random();
    void startRepeat(double sliceBeats, double gateBeats);

    std::array<std::vector<float>, 2> history_;
    int mask_ = 0;
    int write_ = 0;
    double freeBeats_ = 0.0;
    long long lastCycle_ = -1;
    bool wasHeld_ = false;

    // The running repeat: where its slice starts in the history, how long, how much remains.
    bool active_ = false;
    int captureStart_ = 0;
    int sliceSamples_ = 1;
    long long elapsed_ = 0;
    long long remaining_ = 0;
    float wetLevel_ = 0.0f;  // glides, so a repeat fades in and out
    std::uint32_t seed_ = 0x1b873593u;
    std::atomic<bool> repeatingFlag_{false};
};

}  // namespace magda::devices::faust
