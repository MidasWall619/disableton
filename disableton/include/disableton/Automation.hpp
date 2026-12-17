// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: Live's Re-Enable Automation, for lanes a hand gesture overrode.

#pragma once

#include <vector>

#include "core/AutomationManager.hpp"

namespace disableton {

/** @brief True when any lane's automation is overridden (switched off). */
inline bool anyAutomationOverridden() {
    for (const auto& lane : magda::AutomationManager::getInstance().getLanes())
        if (magda::isAutomationPersistentlyDisabled(lane.authorityState))
            return true;
    return false;
}

/** @brief Switches every overridden lane back on, as Live's Re-Enable Automation button does. */
inline int reEnableAutomation() {
    auto& automation = magda::AutomationManager::getInstance();
    std::vector<magda::AutomationLaneId> overridden;
    for (const auto& lane : automation.getLanes())
        if (magda::isAutomationPersistentlyDisabled(lane.authorityState))
            overridden.push_back(lane.id);
    for (auto id : overridden)
        automation.setLaneEnabled(id, true);
    return static_cast<int>(overridden.size());
}

}  // namespace disableton
