// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: finds the custom plug-in folders set in Ableton Live's preferences, so plug-ins
// installed for Live show up without reinstalling. The standard VST3 and Audio Unit folders are
// already searched by JUCE.

#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>
#include <string>
#include <vector>

namespace disableton {

/// Folders where each Live version keeps Preferences.cfg.
inline juce::Array<juce::File> abletonPreferenceFiles() {
    juce::Array<juce::File> files;
#if JUCE_MAC
    const auto root = juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                          .getChildFile("Library/Preferences/Ableton");
#elif JUCE_WINDOWS
    const auto root = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                          .getChildFile("Ableton");
#else
    const juce::File root;
#endif
    if (!root.isDirectory())
        return files;
    for (const auto& live : root.findChildFiles(juce::File::findDirectories, false, "Live *")) {
        for (const auto& candidate : {live.getChildFile("Preferences.cfg"),
                                      live.getChildFile("Preferences/Preferences.cfg")})
            if (candidate.existsAsFile())
                files.add(candidate);
    }
    return files;
}

/**
 * @brief The absolute paths stored in a Live Preferences.cfg. The file is binary; Live writes
 *        its folder settings in it as UTF-16 text, which is all this reads.
 */
inline juce::StringArray pathsInAbletonPreferences(const juce::MemoryBlock& data) {
    juce::StringArray paths;
    const auto* bytes = static_cast<const unsigned char*>(data.getData());
    const size_t size = data.getSize();
    juce::String run;
    const auto looksLikePath = [](const juce::String& text) {
        const bool unixPath = text.startsWithChar('/');
        const bool windowsPath = juce::CharacterFunctions::isLetter(text[0]) &&
                                 text.substring(1, 3) == ":\\";
        return (unixPath || windowsPath) && text.length() > 3;
    };
    const auto flush = [&] {
        // A length or tag byte just before the text can decode as a stray character or two.
        for (int skip = 0; skip <= 2 && skip < run.length(); ++skip) {
            if (looksLikePath(run.substring(skip))) {
                paths.addIfNotAlreadyThere(run.substring(skip));
                break;
            }
        }
        run.clear();
    };
    // Live may store the text at either byte alignment, so both are read.
    for (size_t offset : {size_t{0}, size_t{1}}) {
        for (size_t i = offset; i + 1 < size; i += 2) {
            const auto ch = static_cast<juce::juce_wchar>(bytes[i] | (bytes[i + 1] << 8));
            if (ch >= 0x20 && ch < 0xD800 && ch != 0x7F)
                run += juce::String::charToString(ch);
            else
                flush();
        }
        flush();
    }
    return paths;
}

/// True for a folder that holds a VST3 or Audio Unit, at most three levels down.
inline bool holdsPlugins(const juce::File& folder, int depth = 0) {
    if (!folder.isDirectory() || depth > 3)
        return false;
    for (const auto& child : folder.findChildFiles(juce::File::findFilesAndDirectories, false)) {
        const auto ext = child.getFileExtension().toLowerCase();
        if (ext == ".vst3" || ext == ".component")
            return true;
        if (child.isDirectory() && ext.isEmpty() && holdsPlugins(child, depth + 1))
            return true;
    }
    return false;
}

/// A folder too broad to search for plug-ins (the disk or the home folder itself).
inline bool tooBroadToSearch(const juce::File& folder) {
    const auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    return folder == home || folder.getParentDirectory() == folder ||
           folder.getParentDirectory().getParentDirectory() == folder.getParentDirectory();
}

/// Live's custom plug-in folders that hold VST3s or Audio Units, from every installed Live.
inline std::vector<std::string> abletonPluginFolders() {
    std::vector<std::string> folders;
    for (const auto& prefs : abletonPreferenceFiles()) {
        juce::MemoryBlock data;
        if (!prefs.loadFileAsData(data))
            continue;
        for (const auto& path : pathsInAbletonPreferences(data)) {
            const juce::File folder(path);
            const auto text = folder.getFullPathName().toStdString();
            if (!tooBroadToSearch(folder) && holdsPlugins(folder) &&
                std::ranges::find(folders, text) == folders.end())
                folders.push_back(text);
        }
    }
    return folders;
}

}  // namespace disableton
