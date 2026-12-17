// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins/compiled/MagdaHybridReverbCompiledPlugin.hpp"

#include "plugins/compiled/CompiledPluginRegistry.hpp"

namespace magda::daw::audio::compiled {

constexpr AliasSpec kAliases[] = {
    {"routing", 0, "Routing"},     {"blend", 1, "Blend"},      {"space", 2, "Space"},
    {"predelay", 3, "Predelay"},   {"size", 4, "Size"},        {"decay", 5, "Decay"},
    {"diffusion", 6, "Diffusion"}, {"damping", 7, "Damping"},  {"modulation", 8, "Modulation"},
    {"freeze", 9, "Freeze"},       {"low_cut", 10, "Low Cut"}, {"high_cut", 11, "High Cut"},
    {"width", 12, "Width"},        {"ducking", 13, "Ducking"}, {"mix", 14, "Mix"},
    {"output", 15, "Output"},
};

const CompiledPluginSpec& getMagdaHybridReverbSpec() {
    static const CompiledPluginSpec kSpec{
        .pluginId = MagdaHybridReverbCompiledPlugin::xmlTypeName,
        .displayName = "Hybrid Reverb",
        .browserCategory = "Reverb",
        .description =
            "Disableton's hybrid reverb: a <b>convolution</b> stage playing one of nine built-in "
            "spaces (rooms, halls, a cathedral, a cave, a plate, a spring, a tunnel; Disableton "
            "synthesises them, they are not recordings) and an <b>algorithmic</b> stage with "
            "Size, Decay, Diffusion, Damping, Modulation and Freeze. <b>Routing</b> runs them in "
            "series or in parallel, or either alone, and <b>Blend</b> balances the two. "
            "<b>Ducking</b> tucks the reverb under the dry signal while it plays.",
        .createDevice = [](const DevicePluginCreationContext&) -> std::unique_ptr<MagdaDevice> {
            return std::make_unique<MagdaHybridReverbCompiledPlugin>();
        },
        .aliases = kAliases,
        .aliasCount = static_cast<int>(sizeof(kAliases) / sizeof(kAliases[0])),
    };
    return kSpec;
}

}  // namespace magda::daw::audio::compiled
