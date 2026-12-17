// The Java side (mobile/android/.../GamepadActivity.java) hands controller input here.
#include <jni.h>

#include "audio/MidiBridge.hpp"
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
    const auto note = disableton::gamepad::noteFor(keyCode);
    if (!note)
        return JNI_FALSE;
    using namespace disableton::gamepad;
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
