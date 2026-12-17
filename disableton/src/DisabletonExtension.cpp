// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: names the app through MAGDA's edition hook (magda/daw/extensions/Extension.hpp) and
// adds Live's F1-F8 track activator keys and Re-Enable Automation.

#include <memory>

#include "core/TrackPropertyCommands.hpp"
#include "core/UndoManager.hpp"
#include "disableton/Automation.hpp"
#if JUCE_ANDROID
    #include "disableton/GamepadMapper.hpp"
    #include "disableton/SecondScreen.hpp"
#endif
#include "disableton/StartingSong.hpp"
#include "disableton/TrackActivators.hpp"
#include "extensions/Extension.hpp"
#include "ui/windows/CommandIDs.hpp"
#include "ui/windows/MenuManager.hpp"

namespace disableton {

namespace {

constexpr juce::CommandID kFirstActivatorCommand = magda::CommandIDs::firstExtensionCommand + 0x100;

class DisabletonExtension final : public magda::extensions::Extension,
                                  private juce::ApplicationCommandTarget {
  public:
    const char* id() const override {
        return "disableton";
    }

    std::optional<magda::extensions::Edition> edition() const override {
        magda::extensions::Edition edition;
        edition.productName = "Disableton";
        edition.licenseNotice =
            "Free software under the GNU GPL v3, built on MAGDA. Get the source code";
        edition.licenseUrl = juce::URL("https://github.com/MidasWall619/disableton");
        edition.version = "0.1.0";
        return edition;
    }

    void onStartup(magda::extensions::AppContext&) override {
        if (kOpenStartingSong)
            newProjectHook() = buildStartingSong;
        auto& menus = magda::MenuManager::getInstance();
        menus.addCommandTarget(this);
        transportItems_ = menus.addItems(
            magda::Menu::Transport, magda::MenuSection::End, [](magda::MenuItems& items) {
                items.addItem(
                    "Re-Enable Automation", [] { reEnableAutomation(); },
                    anyAutomationOverridden());
            });
#if JUCE_ANDROID
        controllerItems_ = menus.addItems(
            magda::Menu::Edit, magda::MenuSection::End, [](magda::MenuItems& items) {
                items.addItem("Controller Buttons...", [] { gamepad::showButtonMapper(); });
            });
        secondscreen::start();
#endif
    }

    void onShutdown() override {
        newProjectHook() = nullptr;
        auto& menus = magda::MenuManager::getInstance();
        menus.removeContribution(transportItems_);
#if JUCE_ANDROID
        menus.removeContribution(controllerItems_);
        secondscreen::stop();
#endif
        menus.removeCommandTarget(this);
    }

  private:
    juce::ApplicationCommandTarget* getNextCommandTarget() override {
        return nullptr;
    }

    void getAllCommands(juce::Array<juce::CommandID>& commands) override {
        for (int i = 0; i < kActivatorKeyCount; ++i)
            commands.add(kFirstActivatorCommand + i);
    }

    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& result) override {
        const int index = commandID - kFirstActivatorCommand;
        if (index < 0 || index >= kActivatorKeyCount)
            return;
        result.setInfo("Track " + juce::String(index + 1) + " On/Off",
                       "Switch track " + juce::String(index + 1) + " on or off, as Live's F" +
                           juce::String(index + 1) + " does",
                       "Track", 0);
        const int keys[kActivatorKeyCount] = {juce::KeyPress::F1Key, juce::KeyPress::F2Key,
                                              juce::KeyPress::F3Key, juce::KeyPress::F4Key,
                                              juce::KeyPress::F5Key, juce::KeyPress::F6Key,
                                              juce::KeyPress::F7Key, juce::KeyPress::F8Key};
        result.addDefaultKeypress(keys[index], 0);
    }

    bool perform(const InvocationInfo& info) override {
        const int index = info.commandID - kFirstActivatorCommand;
        if (index < 0 || index >= kActivatorKeyCount)
            return false;
        const auto tracks = activatorTracks(magda::ViewModeController::getInstance().getViewMode());
        if (index >= static_cast<int>(tracks.size()))
            return true;
        const auto* track = magda::TrackManager::getInstance().getTrack(tracks[index]);
        magda::UndoManager::getInstance().executeCommand(
            std::make_unique<magda::SetTrackMuteCommand>(tracks[index], !track->muted));
        return true;
    }

    magda::MenuManager::ContributionId transportItems_ = 0;
    magda::MenuManager::ContributionId controllerItems_ = 0;
};

[[maybe_unused]] const bool registered =
    magda::extensions::registerExtension([]() -> std::unique_ptr<magda::extensions::Extension> {
        return std::make_unique<DisabletonExtension>();
    });

}  // namespace

}  // namespace disableton
