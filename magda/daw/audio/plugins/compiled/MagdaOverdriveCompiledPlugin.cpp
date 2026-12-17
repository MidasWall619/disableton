// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaOverdriveCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"drive", 0, "Drive"}, {"tight", 1, "Tight"}, {"tone", 2, "Tone"},
    {"shape", 3, "Shape"}, {"mix", 4, "Mix"},     {"output", 5, "Output"},
};

const CompiledPluginSpec& getMagdaOverdriveSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaOverdriveCompiledPlugin::xmlTypeName,
        .displayName = "Overdrive",
        .browserCategory = "Distortion",
        .description = "A pedal-style overdrive. <b>Tight</b> cuts the lows before the clipper so "
                       "they stay firm, <b>Drive</b> pushes into the <b>Shape</b> (Soft, Warm "
                       "with even harmonics, or Hard), and <b>Tone</b> sets how bright it ends.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaOverdriveCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
