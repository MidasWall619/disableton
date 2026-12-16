// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton's own checks: our name, what we switch off, and Live's keys.

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <set>
#include <utility>

#include "disableton/Disableton.hpp"
#include "disableton/LiveKeymap.hpp"
#include "magda/daw/core/Config.hpp"
#include "magda/daw/core/UpdateChecker.hpp"
#include "magda/daw/extensions/Extension.hpp"
#include "magda/daw/ui/panels/state/PanelState.hpp"

using namespace magda;

namespace {

juce::ApplicationCommandInfo infoWithKeys(juce::CommandID command,
                                          std::initializer_list<juce::KeyPress> keys) {
    juce::ApplicationCommandInfo info(command);
    for (const auto& key : keys)
        info.addDefaultKeypress(key.getKeyCode(), key.getModifiers());
    return info;
}

}  // namespace

TEST_CASE("Disableton names itself through the edition", "[disableton]") {
    extensions::createExtensions();
    const auto& edition = extensions::currentEdition();
    CHECK(edition.productName == "Disableton");
    CHECK(edition.licenseUrl.toString(false).contains("disableton"));
    CHECK(edition.version.isNotEmpty());
    const auto ids = extensions::loadedExtensionIds();
    CHECK(std::ranges::contains(ids, juce::String("disableton")));
    extensions::destroyExtensions();
}

TEST_CASE("Disableton never checks for MAGDA updates", "[disableton]") {
    auto& config = Config::getInstance();
    const auto wasOn = config.getAutoCheckUpdates();
    const auto lastCheck = config.getLastUpdateCheckTimestamp();
    config.setAutoCheckUpdates(true);
    config.setLastUpdateCheckTimestamp(0);  // long overdue, so MAGDA would check now

    CHECK_FALSE(UpdateChecker::shouldAutoCheck());

    config.setAutoCheckUpdates(wasOn);
    config.setLastUpdateCheckTimestamp(lastCheck);
}

TEST_CASE("The AI chat panel is not in the default layout", "[disableton]") {
    using magda::daw::ui::PanelContentType;
    const auto states = magda::daw::ui::getDefaultPanelStates();
    for (const auto* panel : {&states.leftPanel, &states.rightPanel, &states.bottomPanel})
        CHECK_FALSE(panel->hasContentType(PanelContentType::AIChatConsole));
    CHECK(states.rightPanel.hasContentType(PanelContentType::Inspector));
}

TEST_CASE("Live's keys replace MAGDA's for the commands we list", "[disableton][keys]") {
    using namespace magda::CommandIDs;
    using K = juce::KeyPress;
    const int cmd = juce::ModifierKeys::commandModifier;

    SECTION("Tab switches Session and Arrangement") {
        auto toggle = infoWithKeys(toggleArrangeSession, {});
        disableton::applyLiveKeys(toggleArrangeSession, toggle);
        CHECK(toggle.defaultKeypresses.contains(K(K::tabKey, 0, 0)));

        auto cycle = infoWithKeys(cycleViewForward, {K(K::tabKey, 0, 0)});
        disableton::applyLiveKeys(cycleViewForward, cycle);
        CHECK(cycle.defaultKeypresses.isEmpty());
    }

    SECTION("F1 and F2 are freed for Live's track keys") {
        auto live = infoWithKeys(showLiveView, {K(K::F1Key, 0, 0)});
        disableton::applyLiveKeys(showLiveView, live);
        CHECK(live.defaultKeypresses.isEmpty());
    }

    SECTION("Cmd+L loops the selection, Cmd+U quantizes, F9 records") {
        auto loop =
            infoWithKeys(setLoopFromClip, {K('l', cmd | juce::ModifierKeys::shiftModifier, 0)});
        disableton::applyLiveKeys(setLoopFromClip, loop);
        CHECK(loop.defaultKeypresses.contains(K('l', cmd, 0)));

        auto quantize = infoWithKeys(quantizeSelection, {K('q', 0, 0)});
        disableton::applyLiveKeys(quantizeSelection, quantize);
        CHECK(quantize.defaultKeypresses.contains(K('u', cmd, 0)));
        CHECK_FALSE(quantize.defaultKeypresses.contains(K('q', 0, 0)));

        auto rec = infoWithKeys(record, {});
        disableton::applyLiveKeys(record, rec);
        CHECK(rec.defaultKeypresses.contains(K(K::F9Key, 0, 0)));
    }

    SECTION("Commands we don't list keep MAGDA's keys") {
        auto undoInfo = infoWithKeys(undo, {K('z', cmd, 0)});
        disableton::applyLiveKeys(undo, undoInfo);
        REQUIRE(undoInfo.defaultKeypresses.size() == 1);
        CHECK(undoInfo.defaultKeypresses[0] == K('z', cmd, 0));
    }

    SECTION("No key is given to two of our commands") {
        std::set<std::pair<int, int>> seen;
        for (const auto& binding : disableton::liveKeyBindings())
            for (const auto& key : binding.keys)
                CHECK(seen.insert({key.getKeyCode(), key.getModifiers().getRawFlags()}).second);
    }
}
