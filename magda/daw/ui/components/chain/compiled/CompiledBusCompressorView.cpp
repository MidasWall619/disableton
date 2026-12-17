// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledBusCompressorView.hpp"

#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

constexpr float kMeterRangeDb = 20.0f;
constexpr int kPollMs = 33;
constexpr int kHoldTicks = 45;  // about a second and a half

}  // namespace

CompiledBusCompressorView::CompiledBusCompressorView(juce::String) {
    setInterceptsMouseClicks(false, false);
    startTimer(kPollMs);
}

void CompiledBusCompressorView::bindDevice(std::shared_ptr<magda::daw::audio::MagdaDevice> device) {
    plugin_ =
        std::dynamic_pointer_cast<magda::daw::audio::compiled::MagdaBusCompressorCompiledPlugin>(
            std::move(device));
}

void CompiledBusCompressorView::timerCallback() {
    const float incoming = plugin_ != nullptr
                               ? juce::jlimit(0.0f, kMeterRangeDb, plugin_->getGainReductionDb())
                               : 0.0f;
    const float coeff = incoming > smoothedReductionDb_ ? 0.4f : 0.85f;
    smoothedReductionDb_ = smoothedReductionDb_ * coeff + incoming * (1.0f - coeff);
    if (incoming >= heldReductionDb_) {
        heldReductionDb_ = incoming;
        holdTicks_ = kHoldTicks;
    } else if (--holdTicks_ <= 0) {
        heldReductionDb_ = juce::jmax(0.0f, heldReductionDb_ - 0.5f);
    }
    repaint();
}

void CompiledBusCompressorView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND).darker(0.06f));
    g.fillRect(bounds);

    auto area = bounds.reduced(10.0f, 8.0f);
    if (area.getWidth() < 60.0f || area.getHeight() < 30.0f)
        return;

    const auto border = ActiveTheme::getColour(ActiveTheme::BORDER);
    const auto text = ActiveTheme::getColour(ActiveTheme::TEXT_SECONDARY);
    const auto grColour = ActiveTheme::getColour(ActiveTheme::ACCENT_ATTENTION);

    auto title = area.removeFromTop(14.0f);
    g.setColour(text);
    g.setFont(FontManager::getInstance().getUIFont(10.0f));
    g.drawText("GAIN REDUCTION", title, juce::Justification::centredLeft);
    g.drawText("-" + juce::String(smoothedReductionDb_, 1) + " dB", title,
               juce::Justification::centredRight);

    auto scale = area.removeFromBottom(12.0f);
    area.removeFromBottom(2.0f);
    const auto meter =
        area.withSizeKeepingCentre(area.getWidth(), juce::jmin(area.getHeight(), 22.0f));

    g.setColour(border.withAlpha(0.22f));
    g.fillRoundedRectangle(meter, 2.0f);

    const auto xFor = [&meter](float db) {
        return meter.getRight() - meter.getWidth() * juce::jlimit(0.0f, 1.0f, db / kMeterRangeDb);
    };

    // Reduction grows leftwards from the right edge, as a needle falls.
    const float left = xFor(smoothedReductionDb_);
    g.setColour(grColour.withAlpha(0.85f));
    g.fillRoundedRectangle(meter.withLeft(left), 2.0f);

    if (heldReductionDb_ > 0.05f) {
        const float x = xFor(heldReductionDb_);
        g.setColour(grColour);
        g.drawLine(x, meter.getY(), x, meter.getBottom(), 2.0f);
    }

    g.setColour(border.withAlpha(0.55f));
    g.drawRoundedRectangle(meter, 2.0f, 1.0f);

    g.setColour(text.withAlpha(0.8f));
    g.setFont(FontManager::getInstance().getUIFont(9.0f));
    for (float db : {0.0f, 2.0f, 4.0f, 6.0f, 10.0f, 20.0f}) {
        const float x = xFor(db);
        g.drawLine(x, meter.getBottom(), x, meter.getBottom() + 3.0f, 1.0f);
        g.drawText(db == 0.0f ? "0" : "-" + juce::String(static_cast<int>(db)),
                   juce::Rectangle<float>(x - 14.0f, scale.getY(), 28.0f, scale.getHeight()),
                   juce::Justification::centred);
    }
}

const CompiledPresentationSpec& getMagdaBusCompressorPresentation() {
    using Bus = magda::daw::audio::compiled::MagdaBusCompressorCompiledPlugin;
    // A page per job: the amount, its timing, then what keys it and how it ends.
    static constexpr int kKnobSlots[] = {
        Bus::kThresholdSlot,   Bus::kRatioSlot,    Bus::kMakeupSlot,  //
        Bus::kAttackSlot,      Bus::kReleaseSlot,  Bus::kRangeSlot,   //
        Bus::kKeyHighPassSlot, Bus::kSoftClipSlot, -1,
    };
    static constexpr const char* kKnobPages[] = {"Amount", "Timing", "Key"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = Bus::xmlTypeName,
        .layoutCellCount = Bus::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String pluginId) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledBusCompressorView>(pluginId);
        },
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 300,
        .mixSlot = Bus::kMixSlot,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
