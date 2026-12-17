// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaRepeaterCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"interval", 0, "Interval"}, {"offset", 1, "Offset"}, {"grid", 2, "Grid"},
    {"gate", 3, "Gate"},         {"chance", 4, "Chance"}, {"variation", 5, "Variation"},
    {"decay", 6, "Decay"},       {"mode", 7, "Mode"},     {"hold", 8, "Hold"},
    {"volume", 9, "Volume"},
};

const CompiledPluginSpec& getMagdaRepeaterSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaRepeaterCompiledPlugin::xmlTypeName,
        .displayName = "Repeater",
        .browserCategory = "Delay",
        .description = "Stutters the beat in time with the song. Every <b>Interval</b>, "
                       "<b>Offset</b> sixteenths in, it repeats a <b>Grid</b>-long slice for "
                       "<b>Gate</b> sixteenths, as often as <b>Chance</b> says, each repeat "
                       "quieter by <b>Decay</b>. <b>Hold</b> repeats for as long as it is on.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaRepeaterCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
