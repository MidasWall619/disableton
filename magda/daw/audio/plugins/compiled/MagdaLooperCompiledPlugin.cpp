// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaLooperCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"state", 0, "State"},     {"length", 1, "Length"},     {"speed", 2, "Speed"},
    {"reverse", 3, "Reverse"}, {"feedback", 4, "Feedback"}, {"input", 5, "Input"},
    {"volume", 6, "Volume"},
};

const CompiledPluginSpec& getMagdaLooperSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaLooperCompiledPlugin::xmlTypeName,
        .displayName = "Looper",
        .browserCategory = "Delay",
        .description = "A live looper. Set <b>State</b> to Record to catch a loop, Play to repeat "
                       "it, Overdub to layer on top, Stop to rest and Clear to start again. "
                       "<b>Length</b> is free or a number of bars; <b>Speed</b> and "
                       "<b>Reverse</b> change the playback; <b>Feedback</b> is how much each "
                       "overdub keeps of the old layers.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaLooperCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
