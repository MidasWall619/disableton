// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a drum bus processor of our own, native, no Faust engine.

#pragma once

#include <array>
#include <atomic>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"
#include "devices/faust/effects/Shaper.hpp"

namespace magda::devices::faust {

/**
 * @brief Weight and punch for a drum group in one box.
 *
 * In order: an optional fixed glue compressor, Drive into one of three shapers, a transient
 * shaper that sharpens or softens hits, Damp to tame the top, and Boom: a tuned low resonator
 * that each kick rings, for sub weight the kit didn't have.
 */
class KitBus : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_kit_bus";

    KitBus();

    static constexpr int kCompressSlot = 0;
    static constexpr int kDriveSlot = 1;
    static constexpr int kCrunchSlot = 2;
    static constexpr int kTransientsSlot = 3;
    static constexpr int kDampSlot = 4;
    static constexpr int kBoomSlot = 5;
    static constexpr int kBoomFreqSlot = 6;
    static constexpr int kBoomDecaySlot = 7;
    static constexpr int kMixSlot = 8;
    static constexpr int kOutputSlot = 9;
    static constexpr int kHostSlotCount = 10;

    /// The Boom resonator's level now, 0..1, for a meter.
    float boomLevel() const {
        return boomLevel_.load(std::memory_order_relaxed);
    }

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Kit Bus";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_kit_bus_";
    }
    double tailSeconds() const override {
        return 2.0;
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;
    float real(int slot) const;

    std::array<AdaaShaper, 2> shapers_{};
    float compEnvelope_ = 0.0f;
    std::array<float, 2> fastEnv_{}, slowEnv_{};
    std::array<float, 2> dampS1_{}, dampS2_{};
    float lowS1_ = 0.0f, lowS2_ = 0.0f;  // the kick detector's low-pass
    float boomY1_ = 0.0f, boomY2_ = 0.0f;
    std::atomic<float> boomLevel_{0.0f};
    float mixGain_ = 1.0f, outputGain_ = 1.0f;
    bool primed_ = false;
};

}  // namespace magda::devices::faust
