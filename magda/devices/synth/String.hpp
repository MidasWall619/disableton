// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: String, a physically modelled string with a choice of exciter and body. JUCE-free.

#pragma once

#include <array>
#include <cstdint>
#include <magda/sdk/dsp/Random.hpp>
#include <vector>

#include "devices/synth/SynthCommon.hpp"

namespace magda::devices::synth {

/**
 * @brief A waveguide string: a delay line one period long, a loop filter for loss and stiffness.
 *
 * The exciter (plucked, picked, hammered, bowed or struck by a mallet) feeds the loop, shaped by
 * where it touches the string. A body of a few resonances colours the sum. Twelve voices.
 */
class String final : public Instrument {
  public:
    static constexpr const char* xmlTypeName = "magda_string";
    static constexpr int kVoices = 12;
    enum Slot {
        kExciter,
        kStrikePoint,
        kExciterTone,
        kForce,
        kDecay,
        kDamping,
        kStiffness,
        kRelease,
        kBody,
        kBodyMix,
        kVibrato,
        kVibratoRate,
        kVelocity,
        kTune,
        kWidth,
        kVolume,
        kSlotCount
    };
    enum Exciter { kPluck, kPick, kHammer, kBow, kMallet };

    String();

    sdk::DeviceProperties properties() const override {
        return instrumentProperties();
    }
    void prepare(const sdk::PrepareContext& context) override;
    void reset() override;
    void process(sdk::ProcessContext& context) override;
    std::int64_t tailSamples() const override {
        return static_cast<std::int64_t>(sampleRate_ * 10.0);
    }

    int activeVoices() const;

  private:
    static constexpr int kLineSize = 8192;  // a 20 Hz period at 192 kHz fits
    static constexpr int kExciteSize = 4096;

    struct Voice {
        bool active = false, down = false, sustained = false;
        int note = -1;
        std::uint64_t age = 0;
        double velocity = 1.0;
        std::vector<float> line, excite;
        int write = 0, exciteLeft = 0, exciteAt = 0, delay = 1;
        double thiran = 0.0, thiranX = 0.0, thiranY = 0.0;
        double dispX[2]{}, dispY[2]{};
        double lp = 0.0, loopGain = 0.99, damped = 0.99;
        double bowLevel = 0.0, bowTone = 0.0;
        double vibratoPhase = 0.0;
        double quiet = 0.0;  // samples spent below hearing
        double pan = 0.5;
    };

    /// A band-pass resonance of the body.
    struct Resonator {
        double b0 = 0.0, a1 = 0.0, a2 = 0.0;
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        void set(double hz, double q, double gain, double sampleRate);
        double process(double x) {
            const double y = b0 * (x - x2) - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            return y;
        }
    };

    void handleMidi(const sdk::MidiEvent& event);
    void noteOn(int note, double velocity);
    void noteOff(int note);
    void release(Voice& voice);
    void tune(Voice& voice, double hz);
    void render(float* const* out, int channels, int start, int n);
    void setBody(int body);

    double sampleRate_ = 48000.0;
    std::array<Voice, kVoices> voices_;
    std::array<std::array<Resonator, 4>, 2> body_{};
    int bodyType_ = -1;
    std::uint64_t clock_ = 0;
    bool sustain_ = false;
    double bend_ = 0.0;
    double dcIn_[2]{}, dcOut_[2]{}, dcPole_ = 0.999;
    sdk::Xoshiro256 random_{0x57121A6};

    // Control values for the block.
    int exciter_ = kPluck, bodyChoice_ = 0;
    double point_ = 0.18, tone_ = 0.5, force_ = 0.5, decay_ = 4.0, damping_ = 0.3;
    double stiffness_ = 0.0, releaseMs_ = 120.0, bodyMix_ = 0.5, vibrato_ = 0.0;
    double vibratoRate_ = 5.0, velocityAmount_ = 0.5, tuneCents_ = 0.0, width_ = 0.5;
    double gain_ = 1.0;
};

}  // namespace magda::devices::synth
