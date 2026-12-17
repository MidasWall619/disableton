// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaAutoPanCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"mode", 0, "Mode"},     {"amount", 1, "Amount"},     {"sync", 2, "Sync"},
    {"rate", 3, "Rate"},     {"division", 4, "Division"}, {"shape", 5, "Shape"},
    {"phase", 6, "Phase"},   {"offset", 7, "Offset"},     {"smooth", 8, "Smooth"},
    {"output", 9, "Output"},
};

const CompiledPluginSpec& getMagdaAutoPanSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaAutoPanCompiledPlugin::xmlTypeName,
        .displayName = "Auto Pan",
        .browserCategory = "Modulation",
        .description = "Moves the sound between the speakers (<b>Pan</b>) or its level up and "
                       "down (<b>Tremolo</b>) with an LFO, free in Hz or synced to the tempo. "
                       "<b>Phase</b> sets how far apart the two sides move, <b>Offset</b> where "
                       "the cycle starts, and <b>Smooth</b> rounds the square and random shapes.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaAutoPanCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
