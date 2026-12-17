// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledHybridReverbView.hpp"

#include <cmath>

#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

using Hybrid = magda::devices::faust::HybridReverb;
constexpr float kFloorDb = -60.0f;

float valueOf(const magda::DeviceInfo& device, int slot, float fallback) {
    for (const auto& p : device.parameters)
        if (p.paramIndex == slot)
            return p.currentValue;
    return fallback;
}

}  // namespace

CompiledHybridReverbView::CompiledHybridReverbView(juce::String) {
    setInterceptsMouseClicks(false, false);
}

void CompiledHybridReverbView::updateFromDevice(const magda::DeviceInfo& device) {
    device_ = device;
    repaint();
}

void CompiledHybridReverbView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND).darker(0.06f));
    g.fillRect(bounds);
    auto area = bounds.reduced(10.0f, 8.0f);
    if (area.getWidth() < 80.0f || area.getHeight() < 40.0f)
        return;

    const auto border = ActiveTheme::getColour(ActiveTheme::BORDER);
    const auto text = ActiveTheme::getColour(ActiveTheme::TEXT_SECONDARY);
    const auto convColour = ActiveTheme::getColour(ActiveTheme::ACCENT_PRIMARY);
    const auto algoColour = ActiveTheme::getColour(ActiveTheme::ACCENT_POSITIVE);

    const auto& spaces = Hybrid::spaces();
    const int spaceIndex =
        juce::jlimit(0, static_cast<int>(spaces.size()) - 1,
                     static_cast<int>(std::round(valueOf(device_, Hybrid::kSpaceSlot, 2.0f))));
    const int routing = juce::jlimit(
        0, 3, static_cast<int>(std::round(valueOf(device_, Hybrid::kRoutingSlot, 1.0f))));
    const float blend = juce::jlimit(0.0f, 1.0f, valueOf(device_, Hybrid::kBlendSlot, 0.5f));
    const float decay = juce::jmax(0.05f, valueOf(device_, Hybrid::kDecaySlot, 2.5f));
    const bool frozen = valueOf(device_, Hybrid::kFreezeSlot, 0.0f) >= 0.5f;
    const float predelayS = valueOf(device_, Hybrid::kPredelaySlot, 10.0f) * 0.001f;

    static const char* const kRoutingNames[] = {"Serial", "Parallel", "Algorithm only",
                                                "Convolution only"};
    auto title = area.removeFromTop(14.0f);
    g.setFont(FontManager::getInstance().getUIFont(10.0f));
    g.setColour(text);
    g.drawText(juce::String(spaces[static_cast<size_t>(spaceIndex)].name).toUpperCase(), title,
               juce::Justification::centredLeft);
    g.drawText(juce::String(kRoutingNames[routing]) + (frozen ? "  |  FROZEN" : ""), title,
               juce::Justification::centredRight);
    area.removeFromTop(4.0f);

    g.setColour(border.withAlpha(0.5f));
    g.drawRect(area, 1.0f);

    float convLevel = 1.0f - blend;
    float algoLevel = blend;
    if (routing == 2) {
        convLevel = 0.0f;
        algoLevel = 1.0f;
    } else if (routing == 3) {
        convLevel = 1.0f;
        algoLevel = 0.0f;
    }

    const auto& space = spaces[static_cast<size_t>(spaceIndex)];
    const float span = juce::jmax(2.0f, juce::jmin(10.0f, juce::jmax(decay, space.lowT60) * 1.2f));
    const auto curve = [&](float t60, float level, float start, float cutAt, juce::Colour colour,
                           bool holds) {
        if (level <= 0.001f)
            return;
        juce::Path path;
        const float offsetDb = 20.0f * std::log10(level);
        bool started = false;
        for (int px = 0; px <= static_cast<int>(area.getWidth()); px += 2) {
            const float t = span * static_cast<float>(px) / area.getWidth();
            if (t < start)
                continue;
            float db = offsetDb;
            if (!holds)
                db -= 60.0f * (t - start) / t60;
            if (t > cutAt)
                break;
            db = juce::jmax(kFloorDb, db);
            const float y = area.getY() + area.getHeight() * (db / kFloorDb);
            const float x = area.getX() + static_cast<float>(px);
            if (!started) {
                path.startNewSubPath(x, area.getBottom());
                path.lineTo(x, y);
                started = true;
            } else {
                path.lineTo(x, y);
            }
        }
        if (!started)
            return;
        auto fill = path;
        fill.lineTo(path.getCurrentPosition().x, area.getBottom());
        fill.closeSubPath();
        g.setColour(colour.withAlpha(0.22f));
        g.fillPath(fill);
        g.setColour(colour.withAlpha(0.9f));
        g.strokePath(path, juce::PathStrokeType(1.5f));
    };
    curve(space.lowT60, convLevel, predelayS, predelayS + space.seconds, convColour, false);
    const float algoStart = predelayS + (routing == 0 ? 0.03f : 0.0f);
    curve(decay, algoLevel, algoStart, span, algoColour, frozen);

    g.setFont(FontManager::getInstance().getUIFont(9.0f));
    g.setColour(convColour);
    g.drawText("SPACE", area.reduced(4.0f), juce::Justification::topRight);
    g.setColour(algoColour);
    g.drawText("ALGORITHM", area.reduced(4.0f).withTrimmedTop(11.0f),
               juce::Justification::topRight);
}

const CompiledPresentationSpec& getMagdaHybridReverbPresentation() {
    // Pages: the two stages and how they meet, the algorithm, then the tone and the room.
    static constexpr int kKnobSlots[] = {
        Hybrid::kRoutingSlot,   Hybrid::kSpaceSlot,   Hybrid::kBlendSlot,       //
        Hybrid::kSizeSlot,      Hybrid::kDecaySlot,   Hybrid::kFreezeSlot,      //
        Hybrid::kDiffusionSlot, Hybrid::kDampingSlot, Hybrid::kModulationSlot,  //
        Hybrid::kPredelaySlot,  Hybrid::kLowCutSlot,  Hybrid::kHighCutSlot,     //
        Hybrid::kWidthSlot,     Hybrid::kDuckingSlot, Hybrid::kOutputSlot,
    };
    static constexpr const char* kKnobPages[] = {"Stages", "Algorithm", "Texture", "Tone",
                                                 "Output"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = Hybrid::xmlTypeName,
        .layoutCellCount = Hybrid::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String pluginId) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledHybridReverbView>(pluginId);
        },
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 340,
        .mixSlot = Hybrid::kMixSlot,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
