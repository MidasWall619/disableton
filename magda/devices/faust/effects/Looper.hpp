// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a live looper of our own, native, no Faust engine.

#pragma once

#include <array>
#include <atomic>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"

namespace magda::devices::faust {

/**
 * @brief Records what comes in, then plays it round, and layers more on top.
 *
 * State drives it: Record starts a loop (or layers onto one that exists), Play repeats it,
 * Overdub layers while it plays, Stop rests it at the start, Clear empties it. Length is free,
 * set by when recording ends, or a number of bars, which ends the first pass by itself and goes
 * on layering until State moves on. Speed
 * and Reverse change how it plays back; Feedback is how much of the old layers each overdub
 * keeps.
 */
class Looper : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_looper";

    Looper();

    static constexpr int kStateSlot = 0;
    static constexpr int kLengthSlot = 1;
    static constexpr int kSpeedSlot = 2;
    static constexpr int kReverseSlot = 3;
    static constexpr int kFeedbackSlot = 4;
    static constexpr int kInputSlot = 5;
    static constexpr int kVolumeSlot = 6;
    static constexpr int kHostSlotCount = 7;

    enum class State { Stop, Record, Play, Overdub, Clear };
    static constexpr double kMaxSeconds = 60.0;

    /// The loop's length in seconds (0 when empty) and where playback is, 0..1, for the faceplate.
    float loopSeconds() const {
        return loopSeconds_.load(std::memory_order_relaxed);
    }
    float position() const {
        return position_.load(std::memory_order_relaxed);
    }

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Looper";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_looper_";
    }
    bool producesAudioWithoutInput() const override {
        return true;
    }
    double tailSeconds() const override {
        return kMaxSeconds;
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;
    float real(int slot) const;
    float read(int channel, double at) const;

    std::array<std::vector<float>, 2> buffer_;
    int capacity_ = 0;
    int length_ = 0;          // samples in the loop; 0 is empty
    bool recording_ = false;  // the first pass is still being written
    int targetLength_ = 0;    // the first pass's end when Length is in bars; 0 is free
    double play_ = 0.0;       // playback position, samples
    State previous_ = State::Stop;
    float loopGain_ = 0.0f;  // glides, so starting and stopping don't click
    std::atomic<float> loopSeconds_{0.0f};
    std::atomic<float> position_{0.0f};
};

}  // namespace magda::devices::faust
