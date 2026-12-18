// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/**
 * @file BuiltInPlugins.hpp
 * @brief Phones can't load plug-in files, so the user's own plug-ins are compiled into the app
 *        (iPhone/iPad and Android; disableton/src/BuiltInPlugins.cpp).
 */
namespace juce {
class AudioPluginFormatManager;
class KnownPluginList;
}  // namespace juce

namespace disableton {

void addBuiltInPluginFormat(juce::AudioPluginFormatManager& formats);

/// Lists them, so they show in the plug-in browser without a scan.
void addBuiltInPluginTypes(juce::KnownPluginList& known);

}  // namespace disableton
