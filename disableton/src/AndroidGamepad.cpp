// The Java side (mobile/android/.../GamepadActivity.java) hands controller input here, and the
// Controller Buttons window (Options menu) chooses what each button does.
#include <jni.h>

#include <map>

#include "audio/MidiBridge.hpp"
#include "core/AutomationManager.hpp"
#include "core/ClipCommands.hpp"
#include "core/ClipManager.hpp"
#include "core/SelectionManager.hpp"
#include "core/TrackManager.hpp"
#include "core/UndoManager.hpp"
#include "disableton/GamepadMidi.hpp"
#include "disableton/GamepadMapper.hpp"
#include "disableton/SecondScreen.hpp"
#include "ui/components/common/Toast.hpp"
#include "ui/windows/CommandIDs.hpp"
#include "ui/windows/MenuManager.hpp"

namespace disableton::gamepad {

namespace {

void push(const juce::MidiMessage& message) {
    magda::MidiBridge::getInstance().pushVirtualMidi(magda::gamepadMidiDeviceId(),
                                                     magda::kGamepadMidiDeviceName, message);
}

AxisState axisState;

/// Controllers whose triggers also send L2/R2 keys use those; the rest get them from the axes.
bool triggerKeysSeen = false;

juce::PropertiesFile& settings() {
    static juce::PropertiesFile file([] {
        juce::PropertiesFile::Options options;
        options.applicationName = "Disableton";
        options.filenameSuffix = "controller";
        options.folderName = "Disableton";
        return options;
    }());
    return file;
}

ButtonMap& loadedMap() {
    static ButtonMap map = [] {
        ButtonMap loaded;
        loaded.load(settings().getValue("buttons"));
        return loaded;
    }();
    return map;
}

void runCommand(juce::CommandID id) {
    if (auto* commands = magda::MenuManager::getInstance().getCommandManager())
        commands->invokeDirectly(id, true);
}

/// The selected clips, or with none selected every clip on the selected tracks.
std::vector<magda::ClipId> bounceTargets() {
    auto& selection = magda::SelectionManager::getInstance();
    const auto& clips = selection.getSelectedClips();
    if (!clips.empty())
        return {clips.begin(), clips.end()};
    std::vector<magda::ClipId> onTracks;
    for (auto track : selection.getSelectedTracks())
        for (auto clip : magda::ClipManager::getInstance().getClipsOnTrack(track))
            onTracks.push_back(clip);
    return onTracks;
}

/// MIDI clips on an instrument track become audio where they sit.
void bounceInPlace() {
    auto* engine = magda::TrackManager::getInstance().getAudioEngine();
    if (engine == nullptr)
        return;
    std::vector<magda::ClipId> midi;
    for (auto id : bounceTargets())
        if (const auto* clip = magda::ClipManager::getInstance().getClip(id); clip && clip->isMidi())
            midi.push_back(id);
    if (midi.empty()) {
        magda::daw::ui::Toast::showGlobal("Select a MIDI clip or track to bounce", 3000);
        return;
    }
    auto& undo = magda::UndoManager::getInstance();
    if (midi.size() > 1)
        undo.beginCompoundOperation("Bounce in Place");
    juce::String error;
    for (auto id : midi) {
        auto command = std::make_unique<magda::BounceInPlaceCommand>(id, engine);
        auto* ran = command.get();
        undo.executeCommand(std::move(command));
        if (error.isEmpty())
            error = ran->getErrorMessage();
    }
    if (midi.size() > 1)
        undo.endCompoundOperation();
    if (error.isNotEmpty())
        magda::daw::ui::Toast::showGlobal(error, 5000);
}

void toggleAutomation() {
    auto& automation = magda::AutomationManager::getInstance();
    automation.setGlobalLaneVisibility(!automation.isGlobalLaneVisibilityEnabled());
}

/// Triggers report both as a key and as an axis on some controllers; one press acts once.
bool firstPressOf(int keyCode) {
    static std::map<int, double> lastAt;
    const auto now = juce::Time::getMillisecondCounterHiRes();
    auto& last = lastAt[keyCode];
    const bool first = now - last > 200.0;
    last = now;
    return first;
}

/// Commands act on press; MIDI buttons and drum pads send press and release.
void perform(const ButtonInfo& button, Action action, bool down) {
    switch (action) {
        case Action::MidiButton:
            push(juce::MidiMessage::controllerEvent(kChannel, button.cc, down ? 127 : 0));
            return;
        case Action::DrumPad:
            push(down ? juce::MidiMessage::noteOn(kChannel, button.note, kVelocity)
                      : juce::MidiMessage::noteOff(kChannel, button.note));
            return;
        default:
            break;
    }
    if (!down || !firstPressOf(button.keyCode))
        return;
    switch (action) {
        case Action::Undo: runCommand(magda::CommandIDs::undo); break;
        case Action::Redo: runCommand(magda::CommandIDs::redo); break;
        case Action::Quantize: runCommand(magda::CommandIDs::quantizeSelection); break;
        case Action::Split: runCommand(magda::CommandIDs::splitOrTrim); break;
        case Action::PlayStop: runCommand(magda::CommandIDs::play); break;
        case Action::Stop: runCommand(magda::CommandIDs::stop); break;
        case Action::Record: runCommand(magda::CommandIDs::record); break;
        case Action::Metronome: runCommand(magda::CommandIDs::toggleMetronome); break;
        case Action::BounceInPlace: bounceInPlace(); break;
        case Action::ToggleAutomation: toggleAutomation(); break;
        case Action::BottomScreen: secondscreen::toggleMixerAndBrowser(); break;
        default: break;
    }
}

/// False when the button is left to the app as an ordinary key.
bool handleButton(int keyCode, bool down, bool repeat) {
    const auto* button = buttonFor(keyCode);
    if (button == nullptr)
        return false;
    const auto action = loadedMap().actionFor(*button);
    if (action == Action::Key)
        return false;
    if (!repeat)
        perform(*button, action, down);
    return true;
}

}  // namespace

ButtonMap currentButtonMap() {
    return loadedMap();
}

void applyButtonMap(const ButtonMap& map) {
    loadedMap() = map;
    settings().setValue("buttons", map.save());
    settings().saveIfNeeded();
}

}  // namespace disableton::gamepad

extern "C" {

/// True when the button is ours, so Java keeps it from the rest of the app. A held button's
/// repeats are swallowed, so holding Undo undoes once.
JNIEXPORT jboolean JNICALL Java_com_disableton_app_GamepadActivity_gamepadButton(
    JNIEnv*, jclass, jint keyCode, jboolean down, jboolean repeat) {
    using namespace disableton::gamepad;
    if (keyCode == L2 || keyCode == R2)
        triggerKeysSeen = true;
    return handleButton(keyCode, down, repeat) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_com_disableton_app_GamepadActivity_gamepadAxes(
    JNIEnv*, jclass, jfloat lx, jfloat ly, jfloat rx, jfloat ry, jfloat lt, jfloat rt) {
    using namespace disableton::gamepad;
    for (const auto& message : axisState.update({lx, ly, rx, ry, lt, rt}))
        push(message);
    // Analog triggers pressed past halfway act as the L2 and R2 buttons.
    static bool leftDown = false, rightDown = false;
    if (triggerKeysSeen)
        return;
    if ((lt > 0.5f) != leftDown) {
        leftDown = !leftDown;
        handleButton(L2, leftDown, false);
    }
    if ((rt > 0.5f) != rightDown) {
        rightDown = !rightDown;
        handleButton(R2, rightDown, false);
    }
}

}  // extern "C"
