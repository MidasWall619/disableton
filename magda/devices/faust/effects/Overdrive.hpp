// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a pedal-style overdrive of our own, native, no Faust engine.

#pragma once

#include <array>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"
#include "devices/faust/effects/Shaper.hpp"

namespace magda::devices::faust {

/**
 * @brief Overdrive as a pedal does it: Tight cuts the lows before the clipper so they don't turn
 *        to mud, Drive pushes into the chosen Shape, and Tone sets how bright the result is.
 */
class Overdrive : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_overdrive";

    Overdrive();

    static constexpr int kDriveSlot = 0;
    static constexpr int kTightSlot = 1;
    static constexpr int kToneSlot = 2;
    static constexpr int kShapeSlot = 3;
    static constexpr int kMixSlot = 4;
    static constexpr int kOutputSlot = 5;
    static constexpr int kHostSlotCount = 6;

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Overdrive";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_overdrive_";
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;
    float real(int slot) const;

    std::array<AdaaShaper, 2> shapers_{};
    std::array<float, 2> hpS1_{}, hpS2_{}, lpS1_{}, lpS2_{};
    float driveGain_ = 1.0f, mixGain_ = 1.0f, outputGain_ = 1.0f;
    bool primed_ = false;
};

}  // namespace magda::devices::faust
