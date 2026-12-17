// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: what we switch off in MAGDA for version 1. Switched off, not torn out.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <optional>

#include "core/AutomationStateMachine.hpp"

namespace disableton {

/// The AI chat panel stays out of the default layout, so it never shows.
inline constexpr bool kShowAIChat = false;
/// "Split into Stems" stays out of the clip menu.
inline constexpr bool kShowStemSeparation = false;
/// The footer's Local LLM and Sample Analyzer status icons stay hidden: both are off in our builds.
inline constexpr bool kShowLocalModelStatus = false;
/// No automatic or manual check for MAGDA releases, so it never offers to replace our app.
inline constexpr bool kCheckForUpdates = false;

/// Live's Exclusive Solo and Exclusive Arm, both on by default there: soloing or arming one track
/// turns the others off, unless Cmd (Ctrl on Windows and Linux) is held.
inline constexpr bool kExclusiveSolo = true;
inline constexpr bool kExclusiveArm = true;

/** @brief True while Cmd (Ctrl) is held, which adds to the other tracks' solo or arm, as in Live.
 */
inline bool addsToOtherTracks() {
    return juce::ModifierKeys::currentModifiers.isCommandDown();
}

/// Moving an automated control by hand overrides its automation until it is re-enabled, as in Live.
/// The override is MAGDA's lane power switch (Disabled), so it shows grey and saves with the song.
inline constexpr bool kOverrideAutomationOnTouch = true;

/**
 * @brief Whether a finished hand gesture overrides the lane's automation: it was a touch, not a
 *        recording, and the control's value moved. A click that moves nothing overrides nothing.
 */
inline bool touchOverridesAutomation(magda::AutomationAuthorityState state,
                                     std::optional<double> valueBefore,
                                     std::optional<double> valueNow) {
    return state == magda::AutomationAuthorityState::Touching && valueBefore && valueNow &&
           std::abs(*valueBefore - *valueNow) > 1.0e-6;
}

}  // namespace disableton
