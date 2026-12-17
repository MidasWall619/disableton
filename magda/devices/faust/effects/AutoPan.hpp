// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: an auto pan and tremolo of our own, native, no Faust engine.

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"

namespace magda::devices::faust {

/**
 * @brief Moves the level of each side with an LFO: opposite sides for panning, together for
 *        tremolo.
 *
 * The LFO is free in Hz or a division of the tempo, locked to the song's beats while it plays.
 * Phase sets how far apart the two sides move, Offset where the cycle starts, and Smooth rounds
 * the corners of the square and random shapes.
 */
class AutoPan : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_auto_pan";

    AutoPan();

    static constexpr int kModeSlot = 0;
    static constexpr int kAmountSlot = 1;
    static constexpr int kSyncSlot = 2;
    static constexpr int kRateSlot = 3;
    static constexpr int kDivisionSlot = 4;
    static constexpr int kShapeSlot = 5;
    static constexpr int kPhaseSlot = 6;
    static constexpr int kOffsetSlot = 7;
    static constexpr int kSmoothSlot = 8;
    static constexpr int kOutputSlot = 9;
    static constexpr int kHostSlotCount = 10;

    enum class Mode { Pan, Tremolo };

    /// The gain of one side for an LFO value in [-1, 1]: equal-power in Pan, linear in Tremolo.
    static float sideGain(Mode mode, float amount, float lfo);

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Auto Pan";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_auto_pan_";
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;
    float real(int slot) const;

    double phase_ = 0.0;
    float held_ = 0.0f;
    std::uint32_t random_ = 0x6d2b79f5u;
    std::array<float, 2> gain_{1.0f, 1.0f};
    float outputGain_ = 1.0f;
    bool primed_ = false;
};

}  // namespace magda::devices::faust
