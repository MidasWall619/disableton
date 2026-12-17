// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaKitBusCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"compress", 0, "Compress"},
    {"drive", 1, "Drive"},
    {"crunch", 2, "Crunch"},
    {"transients", 3, "Transients"},
    {"damp", 4, "Damp"},
    {"boom", 5, "Boom"},
    {"boom_freq", 6, "Boom Freq"},
    {"boom_decay", 7, "Boom Decay"},
    {"mix", 8, "Mix"},
    {"output", 9, "Output"},
};

const CompiledPluginSpec& getMagdaKitBusSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaKitBusCompiledPlugin::xmlTypeName,
        .displayName = "Kit Bus",
        .browserCategory = "Dynamics",
        .description = "Weight and punch for a drum group. <b>Compress</b> glues it, <b>Drive</b> "
                       "and <b>Crunch</b> add grit, <b>Transients</b> sharpens or softens the "
                       "hits, <b>Damp</b> tames the top, and <b>Boom</b> rings a tuned low note "
                       "under every kick, at <b>Boom Freq</b> for <b>Boom Decay</b>.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaKitBusCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
