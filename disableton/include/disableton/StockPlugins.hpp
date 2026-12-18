// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: plug-ins packed inside the app itself (disableton/packaging/stock_plugins.sh), so they
// come with every download without an install step.

#pragma once

#include <juce_core/juce_core.h>

#include <string>
#include <vector>

namespace disableton {

/// Mac: Disableton.app/Contents/Resources/Plugins. Windows and Linux: Plugins beside the program.
inline juce::File stockPluginFolder() {
    const auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
#if JUCE_MAC
    return exe.getParentDirectory().getSiblingFile("Resources").getChildFile("Plugins");
#else
    return exe.getParentDirectory().getChildFile("Plugins");
#endif
}

/**
 * @brief The search folders with the stock folder added. It is never saved to settings: an
 *        AppImage mounts at a new path on each launch.
 */
inline std::vector<std::string> withStockPluginFolder(std::vector<std::string> folders) {
    const auto stock = stockPluginFolder();
    if (stock.isDirectory())
        folders.push_back(stock.getFullPathName().toStdString());
    return folders;
}

}  // namespace disableton
