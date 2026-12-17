// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: Wavetable, a polyphonic synth that sweeps through tables of waveforms. JUCE-free.

#pragma once

#include <array>
#include <cstdint>
#include <magda/sdk/dsp/Random.hpp>
#include <string>
#include <vector>

#include "devices/synth/SynthCommon.hpp"

namespace magda::devices::synth {

/**
 * @brief Built-in tables, each a row of waveforms to sweep through, band-limited per octave.
 *
 * Built once and shared by every instance. Each frame is kept at kLevels harmonic limits
 * (1024, 512, ... 1), so a note reads the level whose top harmonic stays under Nyquist.
 */
class WavetableBank {
  public:
    static constexpr int kFrames = 16;
    static constexpr int kLevels = 11;

    static const WavetableBank& instance();
    static const std::vector<std::string>& names();

    int tableCount() const {
        return static_cast<int>(names().size());
    }
    /// The level for a note whose top harmonic may be at most @p maxHarmonic.
    static int levelFor(double maxHarmonic);
    /// One sample of @p table at @p position (0..1) and @p phase (0..1).
    float read(int table, float position, int level, double phase) const;

  private:
    WavetableBank();
    static int lengthOf(int level);
    const float* frame(int table, int frame, int level) const;

    std::vector<float> data_;
    std::array<int, kLevels> levelOffset_{};
    int frameStride_ = 0;
};

/**
 * @brief Two table oscillators with unison, a sub and noise, a filter, two envelopes and an LFO.
 *
 * Position picks a point in each table; the mod envelope and the LFO can sweep it, the cutoff
 * and the pitch. Sixteen voices, with glide from the last note played.
 */
class Wavetable final : public Instrument {
  public:
    static constexpr const char* xmlTypeName = "magda_wavetable";
    static constexpr int kVoices = 16;
    static constexpr int kMaxUnison = 8;
    enum Slot {
        kOsc1Table,
        kOsc1Position,
        kOsc1Octave,
        kOsc1Semi,
        kOsc1Detune,
        kOsc1Level,
        kOsc2Table,
        kOsc2Position,
        kOsc2Octave,
        kOsc2Semi,
        kOsc2Detune,
        kOsc2Level,
        kSubLevel,
        kNoiseLevel,
        kUnison,
        kUnisonDetune,
        kUnisonSpread,
        kFilterType,
        kCutoff,
        kResonance,
        kDrive,
        kKeyTrack,
        kAmpAttack,
        kAmpDecay,
        kAmpSustain,
        kAmpRelease,
        kModAttack,
        kModDecay,
        kModSustain,
        kModRelease,
        kEnvPosition,
        kEnvCutoff,
        kLfoShape,
        kLfoRate,
        kLfoPosition,
        kLfoCutoff,
        kLfoPitch,
        kVelocity,
        kGlide,
        kVolume,
        kSlotCount
    };

    Wavetable();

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
    struct Voice {
        bool active = false, down = false, sustained = false;
        int note = -1;
        std::uint64_t age = 0;
        double velocity = 1.0;
        double pitch = 60.0, glideFrom = 60.0, glideLeft = 0.0;
        std::array<std::array<double, kMaxUnison>, 2> phase{};
        double subPhase = 0.0, lfoPhase = 0.0, lfoHeld = 0.0;
        Adsr amp, mod;
        std::array<Svf, 2> filter{};
    };

    /// Control values read once per block.
    struct Controls {
        std::array<int, 2> table{};
        std::array<float, 2> position{}, level{};
        std::array<double, 2> offset{};  // semitones
        float sub = 0.0f, noise = 0.0f;
        int unison = 1;
        double unisonDetune = 0.0, spread = 0.0;
        int filterType = 0;
        double cutoff = 8000.0, resonance = 0.0, drive = 1.0, keyTrack = 0.0;
        double envPosition = 0.0, envCutoff = 0.0;
        int lfoShape = 0;
        double lfoRate = 1.0, lfoPosition = 0.0, lfoCutoff = 0.0, lfoPitch = 0.0;
        double velocity = 0.0, glideSeconds = 0.0, gain = 1.0;
    };

    void readControls();
    void handleMidi(const sdk::MidiEvent& event);
    void noteOn(int note, double velocity);
    void noteOff(int note);
    void render(float* const* out, int channels, int start, int n);
    double lfo(Voice& voice, double step);

    const WavetableBank& bank_;
    Controls c_;
    double sampleRate_ = 48000.0;
    std::array<Voice, kVoices> voices_{};
    std::uint64_t clock_ = 0;
    double lastNote_ = -1.0;
    double bend_ = 0.0;  // semitones
    bool sustain_ = false;
    sdk::Xoshiro256 random_{0x3A7E7AB1E};
};

}  // namespace magda::devices::synth
