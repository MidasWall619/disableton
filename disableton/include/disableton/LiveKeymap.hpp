// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: Ableton Live's default keys for the commands MAGDA also has.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

#include "ui/windows/CommandIDs.hpp"

namespace disableton {

/// One command's keys in Live. An empty list frees keys that mean something else in Live.
struct LiveKeyBinding {
    juce::CommandID command;
    std::vector<juce::KeyPress> keys;
};

/**
 * @brief The commands whose default keys we change, with Live's keys (Cmd on the Mac, Ctrl
 *        elsewhere). Commands not listed keep MAGDA's defaults.
 */
inline const std::vector<LiveKeyBinding>& liveKeyBindings() {
    using namespace magda::CommandIDs;
    using K = juce::KeyPress;
    constexpr int cmd = juce::ModifierKeys::commandModifier;
    constexpr int shift = juce::ModifierKeys::shiftModifier;
    constexpr int alt = juce::ModifierKeys::altModifier;

    static const std::vector<LiveKeyBinding> bindings{
        // Tab switches Session and Arrangement, as in Live; MAGDA cycled three views.
        {toggleArrangeSession, {K(K::tabKey, 0, 0)}},
        {cycleViewForward, {}},
        // F1-F8 switch tracks on and off, as in Live (src/DisabletonExtension.cpp), so the view
        // keys
        // move; the mixer gets Live's Cmd+Alt+M.
        {showLiveView, {}},
        {showArrangeView, {}},
        {showMixView, {K('m', cmd | alt, 0)}},
        // Cmd+L loops the selection in Live; MAGDA had the two loop commands the other way round.
        {setLoopFromClip, {K('l', cmd, 0)}},
        {toggleClipLoop, {K('l', cmd | shift, 0)}},
        {quantizeSelection, {K('u', cmd, 0)}},
        // MAGDA tracks take audio and MIDI, so both of Live's new-track keys make one.
        {newAudioTrack, {K('t', cmd, 0), K('t', cmd | shift, 0)}},
        {newMidiTrack, {K('g', cmd, 0)}},  // MAGDA's "New Group Track"
        {insertTime, {K('i', cmd, 0)}},
        {record, {K(K::F9Key, 0, 0)}},
        {goToStart, {K(K::homeKey, 0, 0)}},
        {goToEnd, {K(K::endKey, 0, 0)}},
        // H and G were MAGDA's (Cubase's) zoom keys; H is Live's track-height key, so both go.
        {zoomIn, {K('=', 0, 0), K('+', shift, 0), K(K::numberPadAdd, 0, 0)}},
        {zoomOut, {K('-', 0, 0), K(K::numberPadSubtract, 0, 0)}},
        {zoomToSelection, {K('z', 0, 0)}},
        {zoomBack, {K('x', 0, 0)}},
        {zoomToFitWidth, {K('w', 0, 0)}},
        {editCursorEarlier, {K(K::leftKey, 0, 0)}},
        {editCursorLater, {K(K::rightKey, 0, 0)}},
    };
    return bindings;
}

/** @brief Replaces @p info's default keys with Live's when we change that command. */
inline void applyLiveKeys(juce::CommandID command, juce::ApplicationCommandInfo& info) {
    for (const auto& binding : liveKeyBindings()) {
        if (binding.command != command)
            continue;
        info.defaultKeypresses.clearQuick();
        for (const auto& key : binding.keys)
            info.defaultKeypresses.add(key);
        return;
    }
}

}  // namespace disableton
