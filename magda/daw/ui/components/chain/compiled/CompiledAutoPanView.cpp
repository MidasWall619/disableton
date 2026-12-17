// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledAutoPanView.hpp"

#include <cmath>

#include "devices/faust/effects/Filter.hpp"
#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

using AutoPan = magda::devices::faust::AutoPan;
using Filter = magda::devices::faust::Filter;

float valueOf(const magda::DeviceInfo& device, int slot, float fallback) {
    for (const auto& p : device.parameters)
        if (p.paramIndex == slot)
            return p.currentValue;
    return fallback;
}

int choiceOf(const magda::DeviceInfo& device, int slot, int fallback, int count) {
    return juce::jlimit(0, count - 1,
                        static_cast<int>(std::round(valueOf(device, slot, float(fallback)))));
}

}  // namespace

CompiledAutoPanView::CompiledAutoPanView(juce::String) {
    setInterceptsMouseClicks(false, false);
}

void CompiledAutoPanView::updateFromDevice(const magda::DeviceInfo& device) {
    device_ = device;
    repaint();
}

void CompiledAutoPanView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND).darker(0.06f));
    g.fillRect(bounds);
    auto area = bounds.reduced(10.0f, 8.0f);
    if (area.getWidth() < 80.0f || area.getHeight() < 40.0f)
        return;

    const auto border = ActiveTheme::getColour(ActiveTheme::BORDER);
    const auto text = ActiveTheme::getColour(ActiveTheme::TEXT_SECONDARY);
    const auto leftColour = ActiveTheme::getColour(ActiveTheme::ACCENT_PRIMARY);
    const auto rightColour = ActiveTheme::getColour(ActiveTheme::ACCENT_POSITIVE);

    static const char* const kShapes[] = {"SINE",     "TRIANGLE", "SAW UP",
                                          "SAW DOWN", "SQUARE",   "RANDOM"};
    static const char* const kDivisions[] = {"1/32", "1/16T", "1/16",   "1/16D",  "1/8T",
                                             "1/8",  "1/8D",  "1/4T",   "1/4",    "1/4D",
                                             "1/2",  "1 Bar", "2 Bars", "4 Bars", "8 Bars"};
    const auto mode = static_cast<AutoPan::Mode>(choiceOf(device_, AutoPan::kModeSlot, 0, 2));
    const int shapeIndex = choiceOf(device_, AutoPan::kShapeSlot, 0, 6);
    const auto shape = static_cast<Filter::LfoShape>(shapeIndex);
    const float amount = juce::jlimit(0.0f, 1.0f, valueOf(device_, AutoPan::kAmountSlot, 0.5f));
    const bool synced = choiceOf(device_, AutoPan::kSyncSlot, 1, 2) == 1;
    const float spread = mode == AutoPan::Mode::Tremolo
                             ? 0.0f
                             : valueOf(device_, AutoPan::kPhaseSlot, 180.0f) / 360.0f;
    const float offset = valueOf(device_, AutoPan::kOffsetSlot, 0.0f) / 360.0f;

    auto title = area.removeFromTop(14.0f);
    g.setFont(FontManager::getInstance().getUIFont(10.0f));
    g.setColour(text);
    const auto rate =
        synced ? juce::String(kDivisions[choiceOf(device_, AutoPan::kDivisionSlot, 8, 15)])
               : juce::String(valueOf(device_, AutoPan::kRateSlot, 2.0f), 2) + " Hz";
    g.drawText(juce::String(mode == AutoPan::Mode::Pan ? "PAN" : "TREMOLO") + "  " +
                   kShapes[shapeIndex],
               title, juce::Justification::centredLeft);
    g.drawText(rate, title, juce::Justification::centredRight);
    area.removeFromTop(4.0f);
    g.setColour(border.withAlpha(0.5f));
    g.drawRect(area, 1.0f);

    // Random draws a fixed stand-in pattern: the real one is chosen as it plays.
    static constexpr float kHeld[] = {0.6f, -0.4f, 0.9f, -0.8f, 0.1f};
    const auto curve = [&](float shift, bool invertHeld, juce::Colour colour) {
        juce::Path path;
        const int width = static_cast<int>(area.getWidth());
        for (int px = 0; px <= width; ++px) {
            const double p = 2.0 * px / width + offset + shift;
            const float held = kHeld[static_cast<int>(std::floor(p)) % 5] * (invertHeld ? -1 : 1);
            const float gain = AutoPan::sideGain(mode, amount, Filter::lfoValue(shape, p, held));
            const float y = area.getBottom() - 2.0f - (area.getHeight() - 4.0f) * gain;
            if (px == 0)
                path.startNewSubPath(area.getX(), y);
            else
                path.lineTo(area.getX() + static_cast<float>(px), y);
        }
        g.setColour(colour.withAlpha(0.9f));
        g.strokePath(path, juce::PathStrokeType(1.5f));
    };
    curve(spread, spread > 0.0f, rightColour);
    curve(0.0f, false, leftColour);

    g.setFont(FontManager::getInstance().getUIFont(9.0f));
    g.setColour(leftColour);
    g.drawText("L", area.reduced(4.0f), juce::Justification::topRight);
    g.setColour(rightColour);
    g.drawText("R", area.reduced(4.0f).withTrimmedTop(11.0f), juce::Justification::topRight);
}

namespace {

bool autoPanParameterEnabled(const magda::DeviceInfo& device, int slot) {
    const bool synced = choiceOf(device, AutoPan::kSyncSlot, 1, 2) == 1;
    const bool tremolo = choiceOf(device, AutoPan::kModeSlot, 0, 2) == 1;
    switch (slot) {
        case AutoPan::kRateSlot:
            return !synced;
        case AutoPan::kDivisionSlot:
            return synced;
        case AutoPan::kPhaseSlot:
            return !tremolo;
        default:
            return true;
    }
}

}  // namespace

const CompiledPresentationSpec& getMagdaAutoPanPresentation() {
    // Pages: what it does, its speed, then the wave's shape and where it sits.
    static constexpr int kKnobSlots[] = {
        AutoPan::kModeSlot,
        AutoPan::kAmountSlot,
        AutoPan::kShapeSlot,  //
        AutoPan::kSyncSlot,
        AutoPan::kRateSlot,
        AutoPan::kDivisionSlot,  //
        AutoPan::kPhaseSlot,
        AutoPan::kOffsetSlot,
        AutoPan::kSmoothSlot,  //
        AutoPan::kOutputSlot,
        -1,
        -1,
    };
    static constexpr const char* kKnobPages[] = {"Motion", "Speed", "Shape", "Output"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = AutoPan::xmlTypeName,
        .layoutCellCount = AutoPan::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String pluginId) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledAutoPanView>(pluginId);
        },
        .isParameterEnabled = autoPanParameterEnabled,
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 300,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
