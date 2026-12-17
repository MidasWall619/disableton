// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledResonatorsView.hpp"

#include <cmath>

#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

using Resonators = magda::devices::faust::Resonators;

float valueOf(const magda::DeviceInfo& device, int slot, float fallback) {
    for (const auto& p : device.parameters)
        if (p.paramIndex == slot)
            return p.currentValue;
    return fallback;
}

}  // namespace

CompiledResonatorsView::CompiledResonatorsView(juce::String) {
    setInterceptsMouseClicks(false, false);
}

void CompiledResonatorsView::updateFromDevice(const magda::DeviceInfo& device) {
    device_ = device;
    repaint();
}

void CompiledResonatorsView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND).darker(0.06f));
    g.fillRect(bounds);
    auto area = bounds.reduced(10.0f, 8.0f);
    if (area.getWidth() < 80.0f || area.getHeight() < 40.0f)
        return;

    static const char* const kChords[] = {"UNISON",     "OCTAVES",   "FIFTHS",  "MAJOR",
                                          "MINOR",      "SUS4",      "MAJOR 9", "MINOR 9",
                                          "DOMINANT 7", "PENTATONIC"};
    static const char* const kNames[] = {"C",  "C#", "D",  "D#", "E",  "F",
                                         "F#", "G",  "G#", "A",  "A#", "B"};
    const int chordIndex = juce::jlimit(
        0, 9, static_cast<int>(std::round(valueOf(device_, Resonators::kChordSlot, 3.0f))));
    const int root = static_cast<int>(std::round(valueOf(device_, Resonators::kNoteSlot, 48.0f)));
    const auto& chord = Resonators::chords()[static_cast<size_t>(chordIndex)];

    auto title = area.removeFromTop(14.0f);
    g.setFont(FontManager::getInstance().getUIFont(10.0f));
    g.setColour(ActiveTheme::getColour(ActiveTheme::TEXT_SECONDARY));
    g.drawText(juce::String(kNames[root % 12]) + juce::String(root / 12 - 1) + "  " +
                   kChords[chordIndex],
               title, juce::Justification::centredLeft);
    area.removeFromTop(6.0f);

    // Three octaves from the root's C: white keys as cells, the strings' notes lit.
    const int firstC = (root / 12) * 12;
    constexpr int kSpan = 36;
    static constexpr bool kBlack[] = {false, true,  false, true,  false, false,
                                      true,  false, true,  false, true,  false};
    const float keyWidth = area.getWidth() / 21.0f;
    const auto accent = ActiveTheme::getColour(ActiveTheme::ACCENT_PRIMARY);
    const auto lit = [&](int note) {
        for (int interval : chord)
            if (root + interval == note)
                return true;
        return false;
    };
    int white = 0;
    for (int n = firstC; n < firstC + kSpan; ++n) {
        if (kBlack[n % 12])
            continue;
        const auto key = juce::Rectangle<float>(area.getX() + white * keyWidth, area.getY(),
                                                keyWidth, area.getHeight())
                             .reduced(0.5f, 0.0f);
        g.setColour(lit(n) ? accent
                           : ActiveTheme::getColour(ActiveTheme::TEXT_PRIMARY).withAlpha(0.15f));
        g.fillRect(key);
        ++white;
    }
    white = 0;
    for (int n = firstC; n < firstC + kSpan; ++n) {
        if (!kBlack[n % 12]) {
            ++white;
            continue;
        }
        const auto key =
            juce::Rectangle<float>(area.getX() + white * keyWidth - keyWidth * 0.3f, area.getY(),
                                   keyWidth * 0.6f, area.getHeight() * 0.6f);
        g.setColour(lit(n) ? accent.darker(0.3f) : ActiveTheme::getColour(ActiveTheme::BACKGROUND));
        g.fillRect(key);
    }
}

const CompiledPresentationSpec& getMagdaResonatorsPresentation() {
    static constexpr int kKnobSlots[] = {
        Resonators::kNoteSlot,
        Resonators::kChordSlot,
        Resonators::kFineSlot,  //
        Resonators::kDecaySlot,
        Resonators::kBrightSlot,
        Resonators::kSpreadSlot,  //
        Resonators::kOutputSlot,
        -1,
        -1,
    };
    static constexpr const char* kKnobPages[] = {"Tuning", "Ring", "Output"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = Resonators::xmlTypeName,
        .layoutCellCount = Resonators::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String pluginId) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledResonatorsView>(pluginId);
        },
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 280,
        .mixSlot = Resonators::kMixSlot,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
