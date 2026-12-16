// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: what we switch off in MAGDA for version 1. Switched off, not torn out.

#pragma once

namespace disableton {

/// The AI chat panel stays out of the default layout, so it never shows.
inline constexpr bool kShowAIChat = false;
/// "Split into Stems" stays out of the clip menu.
inline constexpr bool kShowStemSeparation = false;
/// No automatic or manual check for MAGDA releases, so it never offers to replace our app.
inline constexpr bool kCheckForUpdates = false;

}  // namespace disableton
