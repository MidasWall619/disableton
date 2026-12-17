// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: small MIDI tools of our own, portable and JUCE-free.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <magda/sdk/device/Device.hpp>
#include <string>
#include <vector>

namespace magda::devices::midi {

/**
 * @brief What every MIDI tool shares: its controls, and the bookkeeping that keeps each note-off
 *        with the note its note-on became.
 *
 * A tool decides once, at the note-on, what a key plays; the key's note-off ends exactly that,
 * however the controls move in between. Two keys that land on one note hold it until both are up.
 * Every event that isn't a note passes through untouched.
 */
class MidiTool : public sdk::Device {
  public:
    MidiTool(std::string pluginId, std::string name, std::vector<sdk::ParameterDescriptor> params);

    sdk::DeviceProperties properties() const override;
    void prepare(const sdk::PrepareContext& context) override;
    void reset() override;
    void process(sdk::ProcessContext& context) override;

    int parameterCount() const override {
        return static_cast<int>(descriptors_.size());
    }
    sdk::ParameterDescriptor parameterDescriptor(int slot) const override;
    float parameterValue(int slot) const override;
    void setParameterValue(int slot, float normalized) override;

    /// The control's value in its own units; a discrete one's choice position.
    float real(int slot) const;
    int choice(int slot) const;

    /// What a key played, or none: the note, its velocity, and when its note-off is due.
    struct Played {
        int note = -1;
        int velocity = 0;
        /// Samples after the note-on that the tool ends the note itself; negative waits for the
        /// key.
        std::int64_t lengthSamples = -1;
    };

  protected:
    /// The note this key plays now, or note -1 to drop it.
    virtual Played onNoteOn(int channel, int note, int velocity,
                            const sdk::ProcessContext& context) = 0;
    /// True when a key's release, not its press, starts the note (Note Length's Release trigger).
    virtual bool playsOnRelease() const {
        return false;
    }

    double sampleRate() const {
        return sampleRate_;
    }
    /// A number in [0, 1), from the tool's own generator.
    float random();
    /// The song's tempo at the block's start, or 120 with no tempo map.
    static double bpmOf(const sdk::ProcessContext& context);

  private:
    struct KeyState {
        int outNote = -1;
        int velocity = 0;
        std::int64_t endsAt = -1;  // absolute sample, or -1 while the key holds it
        int pressedVelocity = 0;   // for a note that sounds on release
    };

    void noteOn(sdk::MidiOutput& out, int channel, int note, int velocity, std::int32_t sample,
                std::uint32_t source);
    void noteOff(sdk::MidiOutput& out, int channel, int note, std::int32_t sample,
                 std::uint32_t source);
    void startKey(sdk::MidiOutput& out, int channel, int key, int velocity, std::int32_t sample,
                  std::uint32_t source, const sdk::ProcessContext& context);
    void endKey(sdk::MidiOutput& out, int channel, int key, std::int32_t sample,
                std::uint32_t source);
    void releaseAll(sdk::MidiOutput& out, std::int32_t sample);
    void endDue(sdk::MidiOutput& out, std::int64_t until);

    std::string pluginId_;
    std::string name_;
    std::vector<sdk::ParameterDescriptor> descriptors_;
    std::vector<sdk::ParameterDomain> domains_;
    std::vector<std::atomic<float>> values_;

    double sampleRate_ = 48000.0;
    std::int64_t clock_ = 0;
    std::uint32_t seed_ = 0x9E3779B9u;
    std::array<std::array<KeyState, 128>, 16> keys_{};
    std::array<std::array<std::uint8_t, 128>, 16> sounding_{};  // keys holding each output note
};

/// Moves every note by semitones, and keeps only those in a key range.
class Transpose final : public MidiTool {
  public:
    static constexpr const char* xmlTypeName = "magda_transpose";
    enum Slot { kShift, kLowest, kHighest, kOutside, kSlotCount };
    Transpose();

  protected:
    Played onNoteOn(int channel, int note, int velocity, const sdk::ProcessContext&) override;
};

/// Moves each note onto a scale, and can then walk it up or down by steps of that scale.
class Scale final : public MidiTool {
  public:
    static constexpr const char* xmlTypeName = "magda_scale";
    enum Slot { kRoot, kScale, kSnap, kDegrees, kSlotCount };
    Scale();

    /// The scale's notes as semitones above the root, for choice @p scale.
    static const std::vector<int>& intervals(int scale);
    /// Where @p note lands for these settings.
    static int map(int note, int root, int scale, int snap, int degrees);

  protected:
    Played onNoteOn(int channel, int note, int velocity, const sdk::ProcessContext&) override;
};

/// Reshapes how hard notes play: an input window, a curve, an output range, randomness.
class Velocity final : public MidiTool {
  public:
    static constexpr const char* xmlTypeName = "magda_velocity";
    enum Slot { kInLow, kInHigh, kCurve, kOutLow, kOutHigh, kRandom, kFixed, kSlotCount };
    Velocity();

    /// The velocity @p velocity becomes, before randomness, with the controls as they are.
    int shape(int velocity) const;

  protected:
    Played onNoteOn(int channel, int note, int velocity, const sdk::ProcessContext&) override;
};

/// Gives every note one length, free or in beats, started by the key's press or its release.
class NoteLength final : public MidiTool {
  public:
    static constexpr const char* xmlTypeName = "magda_note_length";
    enum Slot { kSync, kTime, kDivision, kGate, kTrigger, kSlotCount };
    static constexpr std::array<float, 12> kDivisionBeats{
        0.125f, 0.25f, 0.375f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 8.0f, 16.0f};
    NoteLength();

  protected:
    Played onNoteOn(int channel, int note, int velocity, const sdk::ProcessContext&) override;
    bool playsOnRelease() const override;
};

/// Now and then moves a note by a random number of steps, or skips it.
class Random final : public MidiTool {
  public:
    static constexpr const char* xmlTypeName = "magda_random";
    enum Slot { kChance, kChoices, kStep, kDirection, kSkip, kSlotCount };
    Random();

  protected:
    Played onNoteOn(int channel, int note, int velocity, const sdk::ProcessContext&) override;
};

}  // namespace magda::devices::midi
