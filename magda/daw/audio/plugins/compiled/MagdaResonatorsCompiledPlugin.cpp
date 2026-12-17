// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaResonatorsCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"note", 0, "Note"},   {"fine", 1, "Fine"},     {"chord", 2, "Chord"},
    {"decay", 3, "Decay"}, {"bright", 4, "Bright"}, {"spread", 5, "Spread"},
    {"mix", 6, "Mix"},     {"output", 7, "Output"},
};

const CompiledPluginSpec& getMagdaResonatorsSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaResonatorsCompiledPlugin::xmlTypeName,
        .displayName = "Resonators",
        .browserCategory = "Filter",
        .description = "Five tuned strings the sound rings. <b>Note</b> and <b>Chord</b> set "
                       "their pitches, <b>Decay</b> how long they ring, <b>Bright</b> how much "
                       "top they keep, and <b>Spread</b> how wide they sit.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaResonatorsCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
