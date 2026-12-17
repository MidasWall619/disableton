// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: the owner's SoundBoard MIDI keyboard. Its Right Cmd key sends CC 85 (127 on, 0 off)
// for Live's Automation Arm, which has no keyboard shortcut.

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <optional>

namespace disableton {

constexpr int kSoundBoardAutomationArmCC = 85;

/** @brief On or off when @p msg is the SoundBoard's Automation Arm button, else nothing. */
inline std::optional<bool> soundBoardAutomationArm(const juce::String& deviceName,
                                                   const juce::MidiMessage& msg) {
    if (!deviceName.containsIgnoreCase("SoundBoard") || !msg.isController() ||
        msg.getControllerNumber() != kSoundBoardAutomationArmCC)
        return std::nullopt;
    return msg.getControllerValue() >= 64;
}

}  // namespace disableton
