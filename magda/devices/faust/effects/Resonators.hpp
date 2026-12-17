// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a tuned resonator bank of our own, native, no Faust engine.

#pragma once

#include <array>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"

namespace magda::devices::faust {

/**
 * @brief Five tuned strings the sound rings: Note and Chord set their pitches, Decay how long
 *        they ring, Bright how much top each keeps, Spread how far apart in the stereo field.
 */
class Resonators : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_resonators";

    Resonators();

    static constexpr int kNoteSlot = 0;
    static constexpr int kFineSlot = 1;
    static constexpr int kChordSlot = 2;
    static constexpr int kDecaySlot = 3;
    static constexpr int kBrightSlot = 4;
    static constexpr int kSpreadSlot = 5;
    static constexpr int kMixSlot = 6;
    static constexpr int kOutputSlot = 7;
    static constexpr int kHostSlotCount = 8;

    static constexpr int kVoices = 5;
    /// Each chord's five intervals in semitones above Note.
    static const std::array<std::array<int, kVoices>, 10>& chords();

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Resonators";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_resonators_";
    }
    double tailSeconds() const override {
        return 12.0;
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;
    float real(int slot) const;

    struct Voice {
        std::vector<float> line;
        int write = 0;
        float lowpass = 0.0f;
        float delay = 100.0f;  // samples, glides
    };
    std::array<Voice, kVoices> voices_{};
    int mask_ = 0;
    float mixGain_ = 1.0f, outputGain_ = 1.0f;
    bool primed_ = false;
};

}  // namespace magda::devices::faust
