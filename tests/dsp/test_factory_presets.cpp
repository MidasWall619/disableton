// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: every factory device preset reads, names only its device's parameters, and keeps
// each value inside that parameter's range. The presets come from disableton/tools/make_presets.py.

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <functional>
#include <magda/sdk/preset/Preset.hpp>
#include <map>
#include <memory>
#include <sstream>
#include <string>

#include "devices/faust/effects/AutoPan.hpp"
#include "devices/faust/effects/Bitcrusher.hpp"
#include "devices/faust/effects/BusCompressor.hpp"
#include "devices/faust/effects/Compressor.hpp"
#include "devices/faust/effects/Delay.hpp"
#include "devices/faust/effects/Echo.hpp"
#include "devices/faust/effects/HybridReverb.hpp"
#include "devices/faust/effects/KitBus.hpp"
#include "devices/faust/effects/Overdrive.hpp"
#include "devices/faust/effects/Repeater.hpp"
#include "devices/faust/effects/Resonators.hpp"
#include "devices/faust/effects/Reverb.hpp"

namespace {

namespace faust = magda::devices::faust;

std::unique_ptr<faust::CompiledEffect> deviceFor(const std::string& pluginId) {
    static const std::map<std::string, std::function<std::unique_ptr<faust::CompiledEffect>()>>
        kDevices = {
            {faust::Compressor::xmlTypeName, [] { return std::make_unique<faust::Compressor>(); }},
            {faust::BusCompressor::xmlTypeName,
             [] { return std::make_unique<faust::BusCompressor>(); }},
            {faust::HybridReverb::xmlTypeName,
             [] { return std::make_unique<faust::HybridReverb>(); }},
            {faust::Reverb::xmlTypeName, [] { return std::make_unique<faust::Reverb>(); }},
            {faust::Bitcrusher::xmlTypeName, [] { return std::make_unique<faust::Bitcrusher>(); }},
            {faust::Echo::xmlTypeName, [] { return std::make_unique<faust::Echo>(); }},
            {faust::Delay::xmlTypeName, [] { return std::make_unique<faust::Delay>(); }},
            {faust::AutoPan::xmlTypeName, [] { return std::make_unique<faust::AutoPan>(); }},
            {faust::KitBus::xmlTypeName, [] { return std::make_unique<faust::KitBus>(); }},
            {faust::Overdrive::xmlTypeName, [] { return std::make_unique<faust::Overdrive>(); }},
            {faust::Repeater::xmlTypeName, [] { return std::make_unique<faust::Repeater>(); }},
            {faust::Resonators::xmlTypeName, [] { return std::make_unique<faust::Resonators>(); }},
        };
    const auto it = kDevices.find(pluginId);
    return it != kDevices.end() ? it->second() : nullptr;
}

}  // namespace

TEST_CASE("Disableton's factory presets fit their devices", "[presets][disableton]") {
    const std::filesystem::path root =
        std::filesystem::path(MAGDA_REPO_ROOT) / "resources" / "presets" / "Devices";
    REQUIRE(std::filesystem::is_directory(root));

    int checked = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        if (entry.path().extension() != ".mps")
            continue;
        INFO(entry.path().string());
        std::ifstream file(entry.path());
        std::stringstream text;
        text << file.rdbuf();
        const auto read = magda::sdk::readPreset(text.str());
        REQUIRE(read.ok());
        // The app lists a device's presets under its name; the file is named after the preset.
        CHECK(read.preset->name == entry.path().stem().string());

        auto device = deviceFor(read.preset->deviceType);
        if (device == nullptr)
            continue;  // A device this JUCE-free test cannot build.
        std::map<std::string, int> slots;
        for (int slot = 0; slot < device->hostSlotCount(); ++slot)
            slots[device->hostSlotId(slot)] = slot;
        for (const auto& parameter : read.preset->parameters) {
            INFO(parameter.id);
            const auto slot = slots.find(parameter.id);
            REQUIRE(slot != slots.end());
            const auto& info = device->slotInfo(slot->second);
            CHECK(static_cast<float>(parameter.value) >= info.minValue);
            CHECK(static_cast<float>(parameter.value) <= info.maxValue);
        }
        ++checked;
    }
    CHECK(checked > 0);
}
