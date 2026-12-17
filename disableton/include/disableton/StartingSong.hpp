#pragma once

#include <functional>

#include "core/DeviceInfo.hpp"
#include "core/TrackManager.hpp"

namespace disableton {

inline constexpr bool kOpenStartingSong = true;

/** @brief Runs inside every new project; the app sets it at startup so tests keep empty projects.
 */
inline std::function<void()>& newProjectHook() {
    static std::function<void()> hook;
    return hook;
}

inline magda::DeviceInfo internalDevice(const char* name, const char* id, bool instrument) {
    magda::DeviceInfo device;
    device.name = name;
    device.manufacturer = "MAGDA";
    device.pluginId = id;
    device.uniqueId = id;
    device.fileOrIdentifier = id;
    device.isInstrument = instrument;
    device.deviceType = instrument ? magda::DeviceType::Instrument : magda::DeviceType::Effect;
    device.format = magda::PluginFormat::Internal;
    return device;
}

/** @brief Our starting song: four tracks and two returns, sends down, like Live's default set. */
inline void buildStartingSong() {
    using magda::TrackType;
    auto& tracks = magda::TrackManager::getInstance();

    const auto drums = tracks.createTrack("Drums", TrackType::Media);
    tracks.addDeviceToTrack(drums, internalDevice("Drum Grid", "drumgrid", true));
    const auto bass = tracks.createTrack("Bass", TrackType::Media);
    tracks.addDeviceToTrack(bass, internalDevice("Poly Synth", "magda_polysynth", true));
    const auto keys = tracks.createTrack("Keys", TrackType::Media);
    tracks.addDeviceToTrack(keys, internalDevice("Poly Synth", "magda_polysynth", true));
    const auto audio = tracks.createTrack("Audio", TrackType::Media);

    const auto reverb = tracks.createTrack("A Reverb", TrackType::Aux);
    tracks.addDeviceToTrack(reverb, internalDevice("Reverb", "magda_reverb", false));
    const auto delay = tracks.createTrack("B Delay", TrackType::Aux);
    tracks.addDeviceToTrack(delay, internalDevice("Delay", "magda_delay", false));

    for (const auto source : {drums, bass, keys, audio}) {
        for (const auto ret : {reverb, delay}) {
            tracks.addSend(source, ret);
            if (const auto* returnTrack = tracks.getTrack(ret))
                tracks.setSendLevel(source, returnTrack->auxBusIndex, 0.0f);
        }
    }
}

}  // namespace disableton
