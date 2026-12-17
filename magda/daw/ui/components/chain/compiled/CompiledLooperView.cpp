// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledLooperView.hpp"

#include <cmath>

#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

using Looper = magda::devices::faust::Looper;
constexpr int kPollMs = 40;

float valueOf(const magda::DeviceInfo& device, int slot, float fallback) {
    for (const auto& p : device.parameters)
        if (p.paramIndex == slot)
            return p.currentValue;
    return fallback;
}

}  // namespace

CompiledLooperView::CompiledLooperView(juce::String) {
    setInterceptsMouseClicks(false, false);
    startTimer(kPollMs);
}

CompiledLooperView::~CompiledLooperView() {
    stopTimer();
}

void CompiledLooperView::bindDevice(std::shared_ptr<magda::daw::audio::MagdaDevice> device) {
    plugin_ = std::dynamic_pointer_cast<magda::daw::audio::compiled::MagdaLooperCompiledPlugin>(
        std::move(device));
}

void CompiledLooperView::updateFromDevice(const magda::DeviceInfo& device) {
    device_ = device;
    repaint();
}

void CompiledLooperView::timerCallback() {
    if (plugin_ == nullptr)
        return;
    const float seconds = plugin_->loopSeconds();
    const float position = plugin_->position();
    if (seconds != seconds_ || std::abs(position - position_) > 0.002f) {
        seconds_ = seconds;
        position_ = position;
        repaint();
    }
}

void CompiledLooperView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND).darker(0.06f));
    g.fillRect(bounds);
    auto area = bounds.reduced(10.0f, 8.0f);
    if (area.getWidth() < 80.0f || area.getHeight() < 40.0f)
        return;

    static const char* const kStates[] = {"STOPPED", "RECORDING", "PLAYING", "OVERDUBBING",
                                          "CLEARED"};
    const int state = juce::jlimit(
        0, 4, static_cast<int>(std::round(valueOf(device_, Looper::kStateSlot, 0.0f))));
    const auto accent = ActiveTheme::getColour(ActiveTheme::ACCENT_PRIMARY);
    const auto red = ActiveTheme::getColour(ActiveTheme::SESSION_RECORD);

    auto title = area.removeFromTop(16.0f);
    g.setFont(FontManager::getInstance().getUIFont(11.0f));
    g.setColour(state == 1 || state == 3 ? red : ActiveTheme::getColour(ActiveTheme::TEXT_PRIMARY));
    g.drawText(kStates[state], title, juce::Justification::centredLeft);
    g.setColour(ActiveTheme::getColour(ActiveTheme::TEXT_SECONDARY));
    g.drawText(seconds_ > 0.0f ? juce::String(seconds_, 2) + " s" : juce::String("EMPTY"), title,
               juce::Justification::centredRight);
    area.removeFromTop(8.0f);

    const auto bar =
        area.withSizeKeepingCentre(area.getWidth(), juce::jmin(18.0f, area.getHeight()));
    g.setColour(ActiveTheme::getColour(ActiveTheme::BORDER).withAlpha(0.6f));
    g.drawRect(bar, 1.0f);
    if (seconds_ > 0.0f) {
        g.setColour((state == 3 ? red : accent).withAlpha(0.7f));
        g.fillRect(bar.reduced(2.0f).withWidth((bar.getWidth() - 4.0f) * position_));
    }
}

const CompiledPresentationSpec& getMagdaLooperPresentation() {
    static constexpr int kKnobSlots[] = {
        Looper::kStateSlot, Looper::kLengthSlot,  Looper::kFeedbackSlot,  //
        Looper::kSpeedSlot, Looper::kReverseSlot, -1,                     //
        Looper::kInputSlot, Looper::kVolumeSlot,  -1,
    };
    static constexpr const char* kKnobPages[] = {"Loop", "Playback", "Level"};
    static const CompiledPresentationSpec kSpec{
        .pluginId = Looper::xmlTypeName,
        .layoutCellCount = Looper::kHostSlotCount,
        .layoutCellsPerRow = 3,
        .createPanel = [](juce::String pluginId) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledLooperView>(pluginId);
        },
        .knobSlots = kKnobSlots,
        .knobColumns = 3,
        .knobPageNames = kKnobPages,
        .faceplateWidth = 260,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
