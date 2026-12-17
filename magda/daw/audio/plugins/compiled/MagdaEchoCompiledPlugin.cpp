// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaEchoCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"sync", 0, "Sync"},
    {"time_l", 1, "Time L"},
    {"time_r", 2, "Time R"},
    {"division_l", 3, "Division L"},
    {"division_r", 4, "Division R"},
    {"link", 5, "Link"},
    {"mode", 6, "Mode"},
    {"feedback", 7, "Feedback"},
    {"low_cut", 8, "Low Cut"},
    {"high_cut", 9, "High Cut"},
    {"wobble", 10, "Wobble"},
    {"wobble_rate", 11, "Wobble Rate"},
    {"drive", 12, "Drive"},
    {"ducking", 13, "Ducking"},
    {"freeze", 14, "Freeze"},
    {"width", 15, "Width"},
    {"mix", 16, "Mix"},
    {"output", 17, "Output"},
};

const CompiledPluginSpec& getMagdaEchoSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaEchoCompiledPlugin::xmlTypeName,
        .displayName = "Echo",
        .browserCategory = "Delay",
        .description = "Disableton's character delay. Each side's time is free in ms or a "
                       "<b>Division</b> of the tempo; <b>Link</b> makes the right follow the "
                       "left and <b>Ping Pong</b> bounces the repeats between them. Inside the "
                       "loop <b>Low Cut</b>, <b>High Cut</b> and <b>Drive</b> shape each repeat, "
                       "<b>Wobble</b> bends them like worn tape, <b>Ducking</b> keeps them down "
                       "while you play and <b>Freeze</b> holds what the loop has.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaEchoCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
