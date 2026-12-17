// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledEchoView.hpp"

#include <cmath>

#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

using Echo = magda::devices::faust::Echo;
constexpr const char* kDivisionNames[] = {"1/32", "1/16T", "1/16",  "1/16D",    "1/8T",
                                          "1/8",  "1/8D",  "1/4T",  "1/4",      "1/4D",
                                          "1/2",  "1/2D",  "1 Bar", "1.5 Bars", "2 Bars"};
constexpr int kMaxRepeats = 24;

float valueOf(const magda::DeviceInfo& device, int slot, float fallback) {
    for (const auto& p : device.parameters)
        if (p.paramIndex == slot)
            return p.currentValue;
    return fallback;
}

bool isOn(const magda::DeviceInfo& device, int slot, bool fallback) {
    return valueOf(device, slot, fallback ? 1.0f : 0.0f) >= 0.5f;
}

int divisionOf(const magda::DeviceInfo& device, int slot) {
    return juce::jlimit(0, static_cast<int>(Echo::kDivisionBeats.size()) - 1,
                        static_cast<int>(std::round(valueOf(device, slot, 6.0f))));
}

}  // namespace

CompiledEchoView::CompiledEchoView(juce::String) {
    setInterceptsMouseClicks(false, false);
}

void CompiledEchoView::updateFromDevice(const magda::DeviceInfo& device) {
    device_ = device;
    repaint();
}

void CompiledEchoView::paint(juce::Graphics& g) {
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

    const bool synced = isOn(device_, Echo::kSyncSlot, true);
    const bool linked = isOn(device_, Echo::kLinkSlot, true);
    const bool pingPong = valueOf(device_, Echo::kModeSlot, 0.0f) >= 0.5f;
    const bool frozen = isOn(device_, Echo::kFreezeSlot, false);
    const float feedback =
        frozen ? 1.0f : juce::jlimit(0.0f, 1.0f, valueOf(device_, Echo::kFeedbackSlot, 0.4f));

    // Times in beats when synced, in ms when free; the drawing only needs their ratio.
    const int divL = divisionOf(device_, Echo::kDivisionLeftSlot);
    const int divR = linked ? divL : divisionOf(device_, Echo::kDivisionRightSlot);
    const float msL = valueOf(device_, Echo::kTimeLeftSlot, 375.0f);
    const float msR = linked ? msL : valueOf(device_, Echo::kTimeRightSlot, 375.0f);
    const float timeL =
        juce::jmax(1.0e-3f, synced ? Echo::kDivisionBeats[static_cast<size_t>(divL)] : msL);
    const float timeR =
        juce::jmax(1.0e-3f, synced ? Echo::kDivisionBeats[static_cast<size_t>(divR)] : msR);
    const auto name = [&](int div, float ms) {
        return synced ? juce::String(kDivisionNames[div])
                      : juce::String(juce::roundToInt(ms)) + " ms";
    };

    auto title = area.removeFromTop(14.0f);
    g.setFont(FontManager::getInstance().getUIFont(10.0f));
    g.setColour(text);
    g.drawText("L " + name(divL, msL) + "   R " + name(divR, msR), title,
               juce::Justification::centredLeft);
    g.drawText(juce::String(pingPong ? "PING PONG" : "STEREO") + (frozen ? "  |  FROZEN" : ""),
               title, juce::Justification::centredRight);
    area.removeFromTop(4.0f);

    g.setColour(border.withAlpha(0.5f));
    g.drawRect(area, 1.0f);
    const float mid = area.getCentreY();
    g.drawHorizontalLine(static_cast<int>(mid), area.getX(), area.getRight());

    // Each tap: when it sounds, which side, how loud. Ping pong alternates sides from the left.
    struct Tap {
        float time;
        bool left;
        float level;
    };
    std::vector<Tap> taps;
    if (pingPong) {
        float t = 0.0f;
        float level = 1.0f;
        for (int n = 0; n < kMaxRepeats && level > 0.004f; ++n) {
            const bool left = (n % 2) == 0;
            t += left ? timeL : timeR;
            taps.push_back({t, left, level});
            level *= feedback;
        }
    } else {
        for (const bool left : {true, false}) {
            float level = 1.0f;
            for (int n = 1; n <= kMaxRepeats && level > 0.004f; ++n) {
                taps.push_back({(left ? timeL : timeR) * static_cast<float>(n), left, level});
                level *= feedback;
            }
        }
    }

    const float span = 8.0f * juce::jmax(timeL, timeR);
    const float half = area.getHeight() * 0.5f - 3.0f;
    for (const auto& tap : taps) {
        if (tap.time > span)
            continue;
        const float x = area.getX() + area.getWidth() * tap.time / span;
        const float h = half * juce::jlimit(0.0f, 1.0f, 1.0f + std::log10(tap.level) / 2.0f);
        const auto colour = tap.left ? leftColour : rightColour;
        auto bar = tap.left ? juce::Rectangle<float>(x - 1.5f, mid - h, 3.0f, h)
                            : juce::Rectangle<float>(x - 1.5f, mid, 3.0f, h);
        g.setColour(colour.withAlpha(0.85f));
        g.fillRect(bar);
    }

    g.setFont(FontManager::getInstance().getUIFont(9.0f));
    g.setColour(leftColour);
    g.drawText("L", area.reduced(4.0f), juce::Justification::topRight);
    g.setColour(rightColour);
    g.drawText("R", area.reduced(4.0f), juce::Justification::bottomRight);
}

namespace {

bool echoParameterEnabled(const magda::DeviceInfo& device, int slot) {
    const bool synced = isOn(device, Echo::kSyncSlot, true);
    const bool linked = isOn(device, Echo::kLinkSlot, true);
    const bool frozen = isOn(device, Echo::kFreezeSlot, false);
    switch (slot) {
        case Echo::kTimeLeftSlot:
            return !synced;
        case Echo::kTimeRightSlot:
            return !synced && !linked;
        case Echo::kDivisionLeftSlot:
            return synced;
        case Echo::kDivisionRightSlot:
            return synced && !linked;
        case Echo::kFeedbackSlot:
            return !frozen;
        default:
            return true;
    }
}

}  // namespace

const CompiledPresentationSpec& getMagdaEchoPresentation() {
    // Pages: the times, the loop, the tape, then the space it sits in.
    static constexpr int kKnobSlots[] = {
        Echo::kSyncSlot,         Echo::kLinkSlot,          Echo::kModeSlot,      //
        Echo::kTimeLeftSlot,     Echo::kTimeRightSlot,     Echo::kFeedbackSlot,  //
        Echo::kDivisionLeftSlot, Echo::kDivisionRightSlot, Echo::kFreezeSlot,    //
        Echo::kLowCutSlot,       Echo::kHighCutSlot,       Echo::kDriveSlot,     //
        Echo::kWobbleSlot,       Echo::kWobbleRateSlot,    Echo::kDuckingSlot,   //
        Echo::kWidthSlot,        Echo::kOutputSlot,        -1,
    };
    static constexpr const char* kKnobPages[] = {"Timing", "Free", "Synced",
                                                 "Tone",   "Tape", "Output"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = Echo::xmlTypeName,
        .layoutCellCount = Echo::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String pluginId) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledEchoView>(pluginId);
        },
        .isParameterEnabled = echoParameterEnabled,
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 320,
        .mixSlot = Echo::kMixSlot,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
