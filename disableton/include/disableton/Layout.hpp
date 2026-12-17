// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: where the panels sit and which colours the app opens with.

#pragma once

namespace disableton {

/// Our colour theme, "Wasp": yellow on dark purple (disableton/assets/themes/wasp.json).
inline constexpr const char* kDefaultTheme = "wasp";

/// Track headers sit to the right of the clips (MAGDA's setting is named scrollbarOnLeft).
inline constexpr bool kTrackHeadersOnRight = true;

/// The browser sits on the left of the window and the inspector on the right, starting collapsed.
/// MAGDA has them the other way round. In MAGDA's panel state, "rightPanel" is the panel on the
/// left of the window, so the browser tabs go there.
inline constexpr bool kBrowserOnLeft = true;
inline constexpr bool kInspectorStartsCollapsed = true;

/// Each launch checks for newly installed plug-ins, including those in Live's custom folders.
inline constexpr bool kScanPluginsOnStartup = true;

/// Bumped when the layout above changes, so settings saved by an older Disableton take it up once.
/// Afterwards the person's own changes are kept.
inline constexpr int kLayoutVersion = 2;

}  // namespace disableton
