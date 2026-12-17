#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <vector>

/**
 * @file GamepadMidi.hpp
 * @brief The game controller (the AYN Thor's built-in one): what each button does, and the sticks
 * as MIDI.
 *
 * Every button takes an action from the Controller Buttons window (Options menu, Android only);
 * the defaults are the user's layout. A "MIDI button" sends its own CC (127 held, 0 released) and
 * a "Drum pad" its own note, both learnable. The left stick is a synth joystick: sideways bends
 * pitch, up adds modulation (CC 1), down CC 2. The right stick and analog triggers send CCs.
 */
namespace disableton::gamepad {

/// Android KeyEvent codes.
enum Button : int {
    DpadUp = 19, DpadDown = 20, DpadLeft = 21, DpadRight = 22, A = 96, B = 97, X = 99, Y = 100,
    L1 = 102, R1 = 103, L2 = 104, R2 = 105, L3 = 106, R3 = 107, Start = 108, Select = 109
};

enum class Action {
    Key,  ///< Left to the app as an ordinary key (arrows, Enter, Escape)
    MidiButton,
    DrumPad,
    Undo,
    Redo,
    Quantize,
    Split,
    PlayStop,
    Stop,
    Record,
    BounceInPlace,
    ToggleAutomation,
    Metronome,
    BottomScreen,  ///< Mixer or browser on the second screen; does nothing until that lands
    Nothing,
};

struct ActionInfo {
    Action action;
    const char* id;  ///< Saved in the settings file; never rename
    const char* name;
};

inline constexpr std::array kActions{
    ActionInfo{Action::Key, "key", "Normal key"},
    ActionInfo{Action::MidiButton, "midi", "MIDI button (assignable)"},
    ActionInfo{Action::DrumPad, "drum", "Drum pad"},
    ActionInfo{Action::Undo, "undo", "Undo"},
    ActionInfo{Action::Redo, "redo", "Redo"},
    ActionInfo{Action::Quantize, "quantize", "Quantize"},
    ActionInfo{Action::Split, "split", "Split clip at playhead"},
    ActionInfo{Action::PlayStop, "playstop", "Play / Stop"},
    ActionInfo{Action::Stop, "stop", "Stop"},
    ActionInfo{Action::Record, "record", "Record"},
    ActionInfo{Action::BounceInPlace, "bounce", "Bounce in place"},
    ActionInfo{Action::ToggleAutomation, "automation", "Show / hide automation"},
    ActionInfo{Action::Metronome, "metronome", "Metronome on / off"},
    ActionInfo{Action::BottomScreen, "screen", "Bottom screen: mixer / browser"},
    ActionInfo{Action::Nothing, "none", "Nothing"},
};

struct ButtonInfo {
    int keyCode;
    const char* id;  ///< Saved in the settings file; never rename
    const char* name;
    Action defaultAction;
    int cc;    ///< Sent as a MIDI button
    int note;  ///< Played as a drum pad (General MIDI drums)
};

inline constexpr std::array kButtons{
    ButtonInfo{A, "a", "A", Action::ToggleAutomation, 20, 36},
    ButtonInfo{B, "b", "B", Action::BounceInPlace, 21, 38},
    ButtonInfo{X, "x", "X", Action::Undo, 22, 42},
    ButtonInfo{Y, "y", "Y", Action::Quantize, 23, 46},
    ButtonInfo{L1, "l1", "L1", Action::Split, 24, 39},
    ButtonInfo{R1, "r1", "R1", Action::MidiButton, 25, 49},
    ButtonInfo{L2, "l2", "L2", Action::Stop, 26, 45},
    ButtonInfo{R2, "r2", "R2", Action::Record, 27, 50},
    ButtonInfo{L3, "l3", "Left stick press (L3)", Action::MidiButton, 28, 40},
    ButtonInfo{R3, "r3", "Right stick press (R3)", Action::BottomScreen, 29, 37},
    ButtonInfo{Start, "start", "Start", Action::Key, 30, 51},
    ButtonInfo{Select, "select", "Select", Action::Key, 31, 44},
    // The D-pad is four drum pads: kick, hat, clap, shaker (General MIDI 36, 42, 39, 82).
    ButtonInfo{DpadUp, "up", "D-pad up", Action::DrumPad, 85, 36},
    ButtonInfo{DpadRight, "right", "D-pad right", Action::DrumPad, 88, 42},
    ButtonInfo{DpadDown, "down", "D-pad down", Action::DrumPad, 86, 39},
    ButtonInfo{DpadLeft, "left", "D-pad left", Action::DrumPad, 87, 82},
};

inline const ButtonInfo* buttonFor(int keyCode) {
    for (const auto& button : kButtons)
        if (button.keyCode == keyCode)
            return &button;
    return nullptr;
}

inline std::optional<Action> actionForId(const juce::String& id) {
    for (const auto& info : kActions)
        if (id == info.id)
            return info.action;
    return std::nullopt;
}

inline const char* idForAction(Action action) {
    for (const auto& info : kActions)
        if (info.action == action)
            return info.id;
    return "none";
}

/** @brief What each button does; buttons not set keep their default. */
class ButtonMap {
  public:
    Action actionFor(const ButtonInfo& button) const {
        const auto found = chosen_.find(button.keyCode);
        return found != chosen_.end() ? found->second : button.defaultAction;
    }

    void set(const ButtonInfo& button, Action action) {
        chosen_[button.keyCode] = action;
    }

    void reset() {
        chosen_.clear();
    }

    /// One "button=action" per line, by the stable ids.
    juce::String save() const {
        juce::StringArray lines;
        for (const auto& button : kButtons)
            lines.add(juce::String(button.id) + "=" + idForAction(actionFor(button)));
        return lines.joinIntoString("\n");
    }

    void load(const juce::String& text) {
        chosen_.clear();
        for (const auto& line : juce::StringArray::fromLines(text)) {
            const auto key = line.upToFirstOccurrenceOf("=", false, false).trim();
            const auto action = actionForId(line.fromFirstOccurrenceOf("=", false, false).trim());
            for (const auto& button : kButtons)
                if (key == button.id && action)
                    chosen_[button.keyCode] = *action;
        }
    }

  private:
    std::map<int, Action> chosen_;
};

/// Stick axes in Android's order: left X/Y, right X/Y, then the triggers (0..1).
enum Axis { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger, AxisCount };

inline constexpr int kChannel = 1;
inline constexpr juce::uint8 kVelocity = 100;
inline constexpr float kDeadZone = 0.08f;
inline constexpr int kModCc = 1, kJoyDownCc = 2, kRightXCc = 16, kRightYCc = 17,
                     kLeftTriggerCc = 18, kRightTriggerCc = 19;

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
