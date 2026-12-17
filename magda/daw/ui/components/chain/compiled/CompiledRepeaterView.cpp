// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledRepeaterView.hpp"

#include <cmath>

#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

using Repeater = magda::devices::faust::Repeater;

float valueOf(const magda::DeviceInfo& device, int slot, float fallback) {
    for (const auto& p : device.parameters)
        if (p.paramIndex == slot)
            return p.currentValue;
    return fallback;
}

}  // namespace

CompiledRepeaterView::CompiledRepeaterView(juce::String) {
    setInterceptsMouseClicks(false, false);
}

void CompiledRepeaterView::updateFromDevice(const magda::DeviceInfo& device) {
    device_ = device;
    repaint();
}

void CompiledRepeaterView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND).darker(0.06f));
    g.fillRect(bounds);
    auto area = bounds.reduced(10.0f, 8.0f);
    if (area.getWidth() < 80.0f || area.getHeight() < 40.0f)
        return;

    static const char* const kIntervals[] = {"1/4", "1/2", "1 BAR", "2 BARS", "4 BARS"};
    static const char* const kGrids[] = {"1/32", "1/16T", "1/16", "1/8T",
                                         "1/8",  "1/4T",  "1/4",  "1/2"};
    static const char* const kModes[] = {"MIX", "INSERT", "GATE"};
    const int interval = juce::jlimit(
        0, 4, static_cast<int>(std::round(valueOf(device_, Repeater::kIntervalSlot, 2.0f))));
    const int grid = juce::jlimit(
        0, 7, static_cast<int>(std::round(valueOf(device_, Repeater::kGridSlot, 2.0f))));
    const int mode = juce::jlimit(
        0, 2, static_cast<int>(std::round(valueOf(device_, Repeater::kModeSlot, 1.0f))));
    const bool held = valueOf(device_, Repeater::kHoldSlot, 0.0f) >= 0.5f;
    const int sixteenths =
        static_cast<int>(Repeater::kIntervalBeats[static_cast<size_t>(interval)] * 4.0);
    const int offset =
        static_cast<int>(std::round(valueOf(device_, Repeater::kOffsetSlot, 8.0f))) % sixteenths;
    const int gate = static_cast<int>(std::round(valueOf(device_, Repeater::kGateSlot, 4.0f)));
    const float gridSixteenths =
        static_cast<float>(Repeater::kGridBeats[static_cast<size_t>(grid)] * 4.0);

    auto title = area.removeFromTop(14.0f);
    g.setFont(FontManager::getInstance().getUIFont(10.0f));
    g.setColour(ActiveTheme::getColour(ActiveTheme::TEXT_SECONDARY));
    g.drawText(juce::String("EVERY ") + kIntervals[interval] + "  |  GRID " + kGrids[grid], title,
               juce::Justification::centredLeft);
    g.drawText(juce::String(kModes[mode]) + (held ? "  |  HOLD" : ""), title,
               juce::Justification::centredRight);
    area.removeFromTop(6.0f);

    // One cell per sixteenth across the interval; the repeat's run is lit, its slices marked.
    const auto accent = ActiveTheme::getColour(ActiveTheme::ACCENT_PRIMARY);
    const auto border = ActiveTheme::getColour(ActiveTheme::BORDER);
    const float cell = area.getWidth() / static_cast<float>(sixteenths);
    const auto row =
        area.withSizeKeepingCentre(area.getWidth(), juce::jmin(28.0f, area.getHeight()));
    for (int s = 0; s < sixteenths; ++s) {
        const auto box =
            juce::Rectangle<float>(row.getX() + s * cell, row.getY(), cell, row.getHeight())
                .reduced(juce::jmin(1.0f, cell * 0.1f), 0.0f);
        const int fromStart = (s - offset + sixteenths) % sixteenths;
        const bool lit = held || fromStart < gate;
        g.setColour(lit ? accent.withAlpha(fromStart == 0 ? 0.9f : 0.45f)
                        : border.withAlpha(s % 4 == 0 ? 0.6f : 0.3f));
        g.fillRect(box);
    }
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND));
    for (float t = gridSixteenths; t < static_cast<float>(gate) && gridSixteenths > 0.0f;
         t += gridSixteenths) {
        const float x = row.getX() + (static_cast<float>(offset) + t) * cell;
        if (x < row.getRight())
            g.drawVerticalLine(static_cast<int>(x), row.getY(), row.getBottom());
    }
}

const CompiledPresentationSpec& getMagdaRepeaterPresentation() {
    // Pages: when, what, how it fades, and how it sits with the sound.
    static constexpr int kKnobSlots[] = {
        Repeater::kIntervalSlot,
        Repeater::kOffsetSlot,
        Repeater::kChanceSlot,  //
        Repeater::kGridSlot,
        Repeater::kGateSlot,
        Repeater::kVariationSlot,  //
        Repeater::kDecaySlot,
        Repeater::kVolumeSlot,
        Repeater::kModeSlot,  //
        Repeater::kHoldSlot,
        -1,
        -1,
    };
    static constexpr const char* kKnobPages[] = {"When", "Slice", "Level", "Hold"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = Repeater::xmlTypeName,
        .layoutCellCount = Repeater::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String pluginId) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledRepeaterView>(pluginId);
        },
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 300,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
