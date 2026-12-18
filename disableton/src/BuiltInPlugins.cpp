// SPDX-License-Identifier: GPL-3.0-or-later
#include "disableton/BuiltInPlugins.hpp"

#include <juce_audio_processors/juce_audio_processors.h>

// 3003-y's processor, patched at configure time to be a plug-in instance (disableton/CMakeLists.txt).
#include "PluginProcessor.h"

namespace disableton {
namespace {

constexpr auto kY3003Id = "builtin/3003-y";

/// 3003-y as the app sees a plug-in. Its VST3 says the same name, maker and format, so a project
/// made on a computer finds it here.
void describe3003y(juce::PluginDescription& d) {
    d.name = d.descriptiveName = "3003-y";
    d.manufacturerName = "3003-y";
    d.pluginFormatName = "VST3";
    d.category = "Instrument|Synth";
    d.version = "1.0.0";
    d.fileOrIdentifier = kY3003Id;
    d.uniqueId = d.deprecatedUid = 0x41633379;  // PLUGIN_CODE "Ac3y"
    d.isInstrument = true;
    d.numInputChannels = 0;
    d.numOutputChannels = 2;
    d.hasSharedContainer = false;
}

class BuiltIn3003y final : public Y3003Processor {
  public:
    void fillInPluginDescription(juce::PluginDescription& d) const override {
        describe3003y(d);
    }
};

/// Named "VST3" because the app keys plug-ins on that name; phones have no real VST3 hosting.
class BuiltInFormat final : public juce::AudioPluginFormat {
  public:
    juce::String getName() const override {
        return "VST3";
    }

    void findAllTypesForFile(juce::OwnedArray<juce::PluginDescription>& results,
                             const juce::String& id) override {
        if (id == kY3003Id)
            describe3003y(*results.add(new juce::PluginDescription()));
    }

    bool fileMightContainThisPluginType(const juce::String& id) override {
        return id == kY3003Id;
    }
    juce::String getNameOfPluginFromIdentifier(const juce::String& id) override {
        return id == kY3003Id ? "3003-y" : id;
    }
    bool pluginNeedsRescanning(const juce::PluginDescription&) override {
        return false;
    }
    bool doesPluginStillExist(const juce::PluginDescription& d) override {
        return d.fileOrIdentifier == kY3003Id;
    }
    bool canScanForPlugins() const override {
        return false;
    }
    bool isTrivialToScan() const override {
        return true;
    }
    juce::StringArray searchPathsForPlugins(const juce::FileSearchPath&, bool, bool) override {
        return {};
    }
    juce::FileSearchPath getDefaultLocationsToSearch() override {
        return {};
    }
    bool requiresUnblockedMessageThreadDuringCreation(const juce::PluginDescription&) const override {
        return false;
    }

  private:
    void createPluginInstance(const juce::PluginDescription& d, double sampleRate, int blockSize,
                              PluginCreationCallback callback) override {
        if (d.fileOrIdentifier != kY3003Id) {
            callback(nullptr, "Not a built-in plug-in: " + d.fileOrIdentifier);
            return;
        }
        auto instance = std::make_unique<BuiltIn3003y>();
        instance->setRateAndBufferSizeDetails(sampleRate, blockSize);
        callback(std::move(instance), {});
    }
};

}  // namespace

void addBuiltInPluginFormat(juce::AudioPluginFormatManager& formats) {
    formats.addFormat(std::make_unique<BuiltInFormat>());
}

void addBuiltInPluginTypes(juce::KnownPluginList& known) {
    juce::PluginDescription d;
    describe3003y(d);
    known.addType(d);
}

}  // namespace disableton
