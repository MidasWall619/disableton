// The Java side (mobile/android/.../GamepadActivity.java) hands controller input here.
#include <jni.h>

#include "audio/MidiBridge.hpp"
#include "ui/windows/CommandIDs.hpp"
#include "ui/windows/MenuManager.hpp"
#include "disableton/GamepadMidi.hpp"

namespace {

void push(const juce::MidiMessage& message) {
    magda::MidiBridge::getInstance().pushVirtualMidi(magda::gamepadMidiDeviceId(),
                                                     magda::kGamepadMidiDeviceName, message);
}

disableton::gamepad::AxisState axisState;

}  // namespace

extern "C" {

/// True when the button plays a note, so Java keeps it from the rest of the app.
JNIEXPORT jboolean JNICALL Java_com_disableton_app_GamepadActivity_gamepadButton(
    JNIEnv*, jclass, jint keyCode, jboolean down) {
    using namespace disableton::gamepad;
    if (keyCode == L1) {
        // Split on press only; the same command as Cmd+E.
        if (down)
            if (auto* commands = magda::MenuManager::getInstance().getCommandManager())
                commands->invokeDirectly(magda::CommandIDs::splitOrTrim, true);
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
