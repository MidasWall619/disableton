#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cmath>
#include <optional>
#include <vector>

/**
 * @file GamepadMidi.hpp
 * @brief Turns a game controller (the AYN Thor's built-in one) into MIDI.
 *
 * Face, shoulder and left-stick buttons play General MIDI drum notes, so a Drum Rack answers at
 * once. L1 splits the clip at the cursor (the app's Split command). R1 sends CC 20 (127 held, 0 released) for MIDI Learn. R3 is kept for switching the
 * bottom screen between mixer and browser.
 * The left stick is a synth joystick: sideways bends pitch, up adds modulation (CC 1), down CC 2.
 * The right stick and the analog triggers send CCs, free for MIDI Learn. The D-pad, Start and
 * Select stay ordinary keys.
 */
namespace disableton::gamepad {

/// Android KeyEvent codes for the buttons that play notes.
enum Button : int {
    A = 96, B = 97, X = 99, Y = 100, L1 = 102, R1 = 103, L2 = 104, R2 = 105, L3 = 106
};

/// The drum note a button plays, or none for a button left to the system.
inline std::optional<int> noteFor(int keyCode) {
    switch (keyCode) {
        case A: return 36;   // kick
        case B: return 38;   // snare
        case X: return 42;   // closed hi-hat
        case Y: return 46;   // open hi-hat
        case L2: return 45;  // low tom
        case R2: return 50;  // high tom
        case L3: return 37;  // rim
        default: return std::nullopt;
    }
}

/// Stick axes in Android's order: left X/Y, right X/Y, then the triggers (0..1).
enum Axis { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger, AxisCount };

inline constexpr int kChannel = 1;
inline constexpr juce::uint8 kVelocity = 100;
inline constexpr float kDeadZone = 0.08f;
inline constexpr int kModCc = 1, kJoyDownCc = 2, kRightXCc = 16, kRightYCc = 17,
                     kLeftTriggerCc = 18, kRightTriggerCc = 19, kR1Cc = 20;

inline float withoutDeadZone(float v) {
    const auto magnitude = std::abs(v);
    if (magnitude < kDeadZone)
        return 0.0f;
    return std::copysign((magnitude - kDeadZone) / (1.0f - kDeadZone), v);
}

inline int toCc(float zeroToOne) {
    return juce::jlimit(0, 127, juce::roundToInt(zeroToOne * 127.0f));
}

/** @brief Remembers what was last sent, so a stick resting still sends nothing. */
class AxisState {
  public:
    /// The messages that bring the outputs in line with @p axes; Android's Y points down.
    std::vector<juce::MidiMessage> update(const std::array<float, AxisCount>& axes) {
        std::vector<juce::MidiMessage> out;
        const auto lx = withoutDeadZone(axes[LeftX]);
        const auto ly = -withoutDeadZone(axes[LeftY]);
        const auto bend = juce::jlimit(0, 16383, 8192 + juce::roundToInt(lx * 8191.0f));
        send(out, bend_, bend, [](int v) { return juce::MidiMessage::pitchWheel(kChannel, v); });
        cc(out, kModCc, toCc(std::max(0.0f, ly)));
        cc(out, kJoyDownCc, toCc(std::max(0.0f, -ly)));
        cc(out, kRightXCc, toCc(0.5f + 0.5f * withoutDeadZone(axes[RightX])));
        cc(out, kRightYCc, toCc(0.5f - 0.5f * withoutDeadZone(axes[RightY])));
        cc(out, kLeftTriggerCc, toCc(juce::jlimit(0.0f, 1.0f, axes[LeftTrigger])));
        cc(out, kRightTriggerCc, toCc(juce::jlimit(0.0f, 1.0f, axes[RightTrigger])));
        return out;
    }

  private:
    template <typename Make>
    static void send(std::vector<juce::MidiMessage>& out, int& last, int value, Make make) {
        if (value != last) {
            last = value;
            out.push_back(make(value));
        }
    }

    void cc(std::vector<juce::MidiMessage>& out, int number, int value) {
        send(out, ccs_[static_cast<size_t>(number)], value, [number](int v) {
            return juce::MidiMessage::controllerEvent(kChannel, number, v);
        });
    }

    int bend_ = 8192;
    std::array<int, 128> ccs_ = makeCcs();

    static std::array<int, 128> makeCcs() {
        std::array<int, 128> values{};
        values.fill(0);
        values[kRightXCc] = values[kRightYCc] = 64;
        return values;
    }
};

}  // namespace disableton::gamepad
