// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a character delay of our own, native, no Faust engine.

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"

namespace magda::devices::faust {

/**
 * @brief Stereo or ping-pong echo with a tape-like loop.
 *
 * Each side has its own time, free in ms or a division of the song's tempo. Inside the loop the
 * repeats pass a low cut, a high cut and an optional drive, so each one is darker, thinner or
 * dirtier than the last. Wobble moves the read heads as worn tape does, and a change of time
 * glides, so the repeats bend in pitch rather than click. Freeze closes the loop on what it holds.
 */
class Echo : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_echo";

    Echo();

    static constexpr int kSyncSlot = 0;
    static constexpr int kTimeLeftSlot = 1;
    static constexpr int kTimeRightSlot = 2;
    static constexpr int kDivisionLeftSlot = 3;
    static constexpr int kDivisionRightSlot = 4;
    static constexpr int kLinkSlot = 5;
    static constexpr int kModeSlot = 6;
    static constexpr int kFeedbackSlot = 7;
    static constexpr int kLowCutSlot = 8;
    static constexpr int kHighCutSlot = 9;
    static constexpr int kWobbleSlot = 10;
    static constexpr int kWobbleRateSlot = 11;
    static constexpr int kDriveSlot = 12;
    static constexpr int kDuckingSlot = 13;
    static constexpr int kFreezeSlot = 14;
    static constexpr int kWidthSlot = 15;
    static constexpr int kMixSlot = 16;
    static constexpr int kOutputSlot = 17;
    static constexpr int kHostSlotCount = 18;

    enum class Mode { Stereo, PingPong };

    static constexpr double kMaxSeconds = 4.0;
    /// Division choices, in beats.
    static constexpr std::array<float, 15> kDivisionBeats{
        0.125f, 0.25f / 1.5f, 0.25f, 0.375f, 0.5f / 1.5f, 0.5f, 0.75f, 1.0f / 1.5f,
        1.0f,   1.5f,         2.0f,  3.0f,   4.0f,        6.0f, 8.0f};

    /// The two sides' delay times in seconds now, after Sync and Link.
    std::array<double, 2> delaySeconds() const;

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Echo";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_echo_";
    }
    bool producesAudioWithoutInput() const override {
        return true;
    }
    double tailSeconds() const override {
        return 20.0;
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;
    float real(int slot) const;
    float read(int channel, float delaySamples) const;

    std::array<std::vector<float>, 2> lines_;
    int mask_ = 0;
    int write_ = 0;
    std::array<float, 2> delay_{};  // smoothed, samples
    bool primed_ = false;
    std::array<float, 2> hpS1_{}, hpS2_{}, lpS1_{}, lpS2_{};
    double wowPhase_ = 0.0;
    double flutterPhase_ = 0.0;
    float flutterNoise_ = 0.0f;
    std::uint32_t random_ = 0x2545f491u;
    float duckEnvelope_ = 0.0f;
    float feedbackGain_ = 0.0f, mixGain_ = 0.0f, widthGain_ = 1.0f, outputGain_ = 1.0f;
};

}  // namespace magda::devices::faust
