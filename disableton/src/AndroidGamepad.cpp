// The Java side (mobile/android/.../GamepadActivity.java) hands controller input here.
#include <jni.h>

#include "audio/MidiBridge.hpp"
#include "core/AutomationManager.hpp"
#include "core/ClipCommands.hpp"
#include "core/ClipManager.hpp"
#include "core/SelectionManager.hpp"
#include "core/TrackManager.hpp"
#include "core/UndoManager.hpp"
#include "ui/components/common/Toast.hpp"
#include "ui/windows/CommandIDs.hpp"
#include "ui/windows/MenuManager.hpp"
#include "disableton/GamepadMidi.hpp"

namespace {

void push(const juce::MidiMessage& message) {
    magda::MidiBridge::getInstance().pushVirtualMidi(magda::gamepadMidiDeviceId(),
                                                     magda::kGamepadMidiDeviceName, message);
}

disableton::gamepad::AxisState axisState;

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

/// The editing keys, on press: true for a button that has one.
bool runEditingKey(int keyCode) {
    using namespace disableton::gamepad;
    switch (keyCode) {
        case A: toggleAutomation(); return true;
        case B: bounceInPlace(); return true;
        case X: runCommand(magda::CommandIDs::undo); return true;
        case Y: runCommand(magda::CommandIDs::quantizeSelection); return true;
        case L1: runCommand(magda::CommandIDs::splitOrTrim); return true;
        default: return false;
    }
}

}  // namespace

extern "C" {

/// True when the button is ours, so Java keeps it from the rest of the app. A held button's
/// repeats are swallowed, so holding X undoes once.
JNIEXPORT jboolean JNICALL Java_com_disableton_app_GamepadActivity_gamepadButton(
    JNIEnv*, jclass, jint keyCode, jboolean down, jboolean repeat) {
    using namespace disableton::gamepad;
    const bool editing =
        keyCode == A || keyCode == B || keyCode == X || keyCode == Y || keyCode == L1;
    if (repeat)
        return editing || keyCode == R1 || noteFor(keyCode) ? JNI_TRUE : JNI_FALSE;
    if (editing) {
        if (down)
            runEditingKey(keyCode);
        return JNI_TRUE;
    }
    if (keyCode == R1) {
        push(juce::MidiMessage::controllerEvent(kChannel, kR1Cc, down ? 127 : 0));
        return JNI_TRUE;
    }
    const auto note = noteFor(keyCode);
    if (!note)
        return JNI_FALSE;
    push(down ? juce::MidiMessage::noteOn(kChannel, *note, kVelocity)
              : juce::MidiMessage::noteOff(kChannel, *note));
    return JNI_TRUE;
}

JNIEXPORT void JNICALL Java_com_disableton_app_GamepadActivity_gamepadAxes(
    JNIEnv*, jclass, jfloat lx, jfloat ly, jfloat rx, jfloat ry, jfloat lt, jfloat rt) {
    for (const auto& message : axisState.update({lx, ly, rx, ry, lt, rt}))
        push(message);
}

}  // extern "C"
