// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledDriveViews.hpp"

#include <cmath>

#include "devices/faust/effects/Shaper.hpp"
#include "plugins/compiled/MagdaKitBusCompiledPlugin.hpp"
#include "plugins/compiled/MagdaOverdriveCompiledPlugin.hpp"
#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

using Shaper = magda::devices::faust::AdaaShaper;
using KitBus = magda::devices::faust::KitBus;
using Overdrive = magda::devices::faust::Overdrive;

float valueOf(const magda::DeviceInfo& device, int slot, float fallback) {
    for (const auto& p : device.parameters)
        if (p.paramIndex == slot)
            return p.currentValue;
    return fallback;
}

}  // namespace

CompiledDriveCurveView::CompiledDriveCurveView(Layout layout) : layout_(layout) {
    setInterceptsMouseClicks(false, false);
}

void CompiledDriveCurveView::updateFromDevice(const magda::DeviceInfo& device) {
    device_ = device;
    repaint();
}

void CompiledDriveCurveView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND).darker(0.06f));
    g.fillRect(bounds);
    auto area = bounds.reduced(10.0f, 8.0f);
    if (area.getWidth() < 60.0f || area.getHeight() < 40.0f)
        return;

    static const char* const kShapes[] = {"SOFT", "WARM", "HARD"};
    const int shapeIndex = juce::jlimit(
        0, 2,
        static_cast<int>(std::round(valueOf(device_, layout_.shapeSlot, layout_.defaultShape))));
    const float drive = juce::jlimit(0.0f, 1.0f, valueOf(device_, layout_.driveSlot, 0.5f));
    const float driveDb = layout_.minDb + drive * (layout_.maxDb - layout_.minDb);

    auto title = area.removeFromTop(14.0f);
    g.setFont(FontManager::getInstance().getUIFont(10.0f));
    g.setColour(ActiveTheme::getColour(ActiveTheme::TEXT_SECONDARY));
    g.drawText(kShapes[shapeIndex], title, juce::Justification::centredLeft);
    g.drawText("+" + juce::String(driveDb, 1) + " dB", title, juce::Justification::centredRight);
    area.removeFromTop(4.0f);

    // Square, centred: input -1..1 across, output -1..1 up.
    const float side = juce::jmin(area.getWidth(), area.getHeight());
    const auto plot = juce::Rectangle<float>(side, side).withCentre(area.getCentre());
    g.setColour(ActiveTheme::getColour(ActiveTheme::BORDER).withAlpha(0.5f));
    g.drawRect(plot, 1.0f);
    g.drawHorizontalLine(static_cast<int>(plot.getCentreY()), plot.getX(), plot.getRight());
    g.drawVerticalLine(static_cast<int>(plot.getCentreX()), plot.getY(), plot.getBottom());

    Shaper shaper;
    shaper.setCurve(static_cast<Shaper::Curve>(shapeIndex));
    const float gain = std::pow(10.0f, driveDb / 20.0f);
    juce::Path path;
    const int steps = static_cast<int>(plot.getWidth());
    for (int i = 0; i <= steps; ++i) {
        const float x = -1.0f + 2.0f * static_cast<float>(i) / static_cast<float>(steps);
        const float y = juce::jlimit(-1.0f, 1.0f, shaper.shape(x * gain));
        const float px = plot.getX() + plot.getWidth() * static_cast<float>(i) / steps;
        const float py = plot.getCentreY() - y * plot.getHeight() * 0.5f;
        if (i == 0)
            path.startNewSubPath(px, py);
        else
            path.lineTo(px, py);
    }
    g.setColour(ActiveTheme::getColour(ActiveTheme::ACCENT_PRIMARY));
    g.strokePath(path, juce::PathStrokeType(1.6f));
}

const CompiledPresentationSpec& getMagdaKitBusPresentation() {
    // Pages: the grit, the hits, the boom, then the glue and the level.
    static constexpr int kKnobSlots[] = {
        KitBus::kDriveSlot,      KitBus::kCrunchSlot,   KitBus::kDampSlot,    //
        KitBus::kTransientsSlot, KitBus::kCompressSlot, KitBus::kOutputSlot,  //
        KitBus::kBoomSlot,       KitBus::kBoomFreqSlot, KitBus::kBoomDecaySlot,
    };
    static constexpr const char* kKnobPages[] = {"Drive", "Punch", "Boom"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = KitBus::xmlTypeName,
        .layoutCellCount = KitBus::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledDriveCurveView>(CompiledDriveCurveView::Layout{
                KitBus::kDriveSlot, KitBus::kCrunchSlot, 0.0f, 30.0f, 0.0f});
        },
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 220,
        .mixSlot = KitBus::kMixSlot,
    };
    return kSpec;
}

const CompiledPresentationSpec& getMagdaOverdrivePresentation() {
    static constexpr int kKnobSlots[] = {
        Overdrive::kDriveSlot, Overdrive::kTightSlot,  Overdrive::kToneSlot,  //
        Overdrive::kShapeSlot, Overdrive::kOutputSlot, -1,
    };
    static constexpr const char* kKnobPages[] = {"Drive", "Output"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = Overdrive::xmlTypeName,
        .layoutCellCount = Overdrive::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledDriveCurveView>(CompiledDriveCurveView::Layout{
                Overdrive::kDriveSlot, Overdrive::kShapeSlot, 6.0f, 46.0f, 1.0f});
        },
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 220,
        .mixSlot = Overdrive::kMixSlot,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
