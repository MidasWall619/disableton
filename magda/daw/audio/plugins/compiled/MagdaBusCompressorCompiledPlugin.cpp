// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaBusCompressorCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"threshold", 0, "Threshold"},
    {"ratio", 1, "Ratio"},
    {"attack", 2, "Attack"},
    {"release", 3, "Release"},
    {"makeup", 4, "Makeup"},
    {"range", 5, "Range"},
    {"mix", 6, "Mix"},
    {"sc_hpf", 7, "SC HPF"},
    {"soft_clip", 8, "Soft Clip"},
};

const CompiledPluginSpec& getMagdaBusCompressorSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaBusCompressorCompiledPlugin::xmlTypeName,
        .displayName = "Bus Compressor",
        .browserCategory = "Dynamics",
        .description = "Disableton's bus compressor, for gluing a mix, drums or a group together. "
                       "Stepped <b>Ratio</b>, <b>Attack</b> and <b>Release</b>; <b>Auto</b> "
                       "release lets single peaks go quickly and steady pressure slowly. "
                       "<b>Range</b> caps the gain reduction, <b>SC HPF</b> keeps the low end "
                       "from pumping it, <b>Soft Clip</b> rounds off peaks above full scale, and "
                       "<b>Mix</b> blends in the dry signal. Takes a sidechain key.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaBusCompressorCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
