// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: the warp modes we add to MAGDA's (magda/daw/core/TimeStretchModes.hpp).

#pragma once

namespace disableton {

/// Live's Beats warping, the pinned project-file integer. Far from MAGDA's own numbers (0, 3, 4,
/// 15), so a mode MAGDA adds later can't land on it.
inline constexpr int kBeatsStretchMode = 1001;

}  // namespace disableton
