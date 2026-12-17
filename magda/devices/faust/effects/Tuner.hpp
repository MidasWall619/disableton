// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a tuner of our own, native, no Faust engine.

#pragma once

#include <array>
#include <atomic>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"

namespace magda::devices::faust {

/**
 * @brief Finds the pitch of what passes through it, for the faceplate's note and cents.
 *
 * The sound passes untouched (or muted, to tune silently). Pitch detection is YIN on the input
 * taken down to a quarter of the rate, about 45 times a second, from 30 Hz to 1.5 kHz.
 */
class Tuner : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_tuner";

    Tuner();

    static constexpr int kReferenceSlot = 0;
    static constexpr int kMuteSlot = 1;
    static constexpr int kHostSlotCount = 2;

    /// The detected pitch in Hz, or 0 when there is none to read.
    float pitchHz() const {
        return pitchHz_.load(std::memory_order_relaxed);
    }
    /// YIN on @p x (@p size samples at @p rate): the pitch in Hz, or 0 when it finds none.
    static float detect(const float* x, int size, float rate, float minHz, float maxHz);

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Tuner";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_tuner_";
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    static constexpr int kDecimation = 4;
    static constexpr int kWindow = 1024;  // decimated samples analysed each time

    std::vector<float> ring_;  // decimated input, the last kWindow samples
    std::vector<float> scratch_;
    int write_ = 0;
    int phase_ = 0;  // input samples into the current decimation group
    float accumulator_ = 0.0f;
    int sinceAnalysis_ = 0;  // decimated samples since the last analysis
    std::atomic<float> pitchHz_{0.0f};
};

}  // namespace magda::devices::faust
