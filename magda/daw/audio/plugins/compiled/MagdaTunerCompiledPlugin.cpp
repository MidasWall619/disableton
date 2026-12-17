// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaTunerCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"reference", 0, "Reference"},
    {"mute", 1, "Mute"},
};

const CompiledPluginSpec& getMagdaTunerSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaTunerCompiledPlugin::xmlTypeName,
        .displayName = "Tuner",
        .browserCategory = "Utility",
        .description = "Shows the note you play and how many cents sharp or flat it is. "
                       "<b>Reference</b> sets the pitch of A; <b>Mute</b> silences the sound "
                       "while you tune.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaTunerCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
