// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: Live's F1-F8 track activator keys.

#pragma once

#include <vector>

#include "core/TrackManager.hpp"
#include "core/ViewModeController.hpp"

namespace disableton {

inline constexpr int kActivatorKeyCount = 8;

/**
 * @brief The tracks F1 to F8 switch on and off: audio, MIDI and group tracks as they are listed in
 *        the current view, leaving out return (aux), chord, separator, pad and master tracks.
 */
inline std::vector<magda::TrackId> activatorTracks(magda::ViewMode mode) {
    using magda::TrackType;
    auto& tracks = magda::TrackManager::getInstance();
    std::vector<magda::TrackId> result;
    for (auto id : tracks.getVisibleTracks(mode)) {
        const auto* track = tracks.getTrack(id);
        if (track != nullptr &&
            (track->type == TrackType::Media || track->type == TrackType::Group))
            result.push_back(id);
    }
    return result;
}

}  // namespace disableton
