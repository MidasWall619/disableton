// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compiled/CompiledTunerView.hpp"

#include <cmath>

#include "ui/themes/ActiveTheme.hpp"
#include "ui/themes/FontManager.hpp"

namespace magda::daw::ui {

namespace {

using Tuner = magda::devices::faust::Tuner;
constexpr int kPollMs = 50;

float valueOf(const magda::DeviceInfo& device, int slot, float fallback) {
    for (const auto& p : device.parameters)
        if (p.paramIndex == slot)
            return p.currentValue;
    return fallback;
}

}  // namespace

CompiledTunerView::CompiledTunerView(juce::String) {
    setInterceptsMouseClicks(false, false);
    startTimer(kPollMs);
}

CompiledTunerView::~CompiledTunerView() {
    stopTimer();
}

void CompiledTunerView::bindDevice(std::shared_ptr<magda::daw::audio::MagdaDevice> device) {
    plugin_ = std::dynamic_pointer_cast<magda::daw::audio::compiled::MagdaTunerCompiledPlugin>(
        std::move(device));
}

void CompiledTunerView::updateFromDevice(const magda::DeviceInfo& device) {
    device_ = device;
    repaint();
}

void CompiledTunerView::timerCallback() {
    if (plugin_ == nullptr)
        return;
    const float hz = plugin_->pitchHz();
    // A light glide steadies the needle; a new note jumps straight to it.
    const float next = hz <= 0.0f || hz_ <= 0.0f || std::abs(std::log2(hz / hz_)) > 0.05f
                           ? hz
                           : hz_ + 0.4f * (hz - hz_);
    if (next != hz_) {
        hz_ = next;
        repaint();
    }
}

void CompiledTunerView::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BACKGROUND).darker(0.06f));
    g.fillRect(bounds);
    auto area = bounds.reduced(10.0f, 8.0f);
    if (area.getWidth() < 80.0f || area.getHeight() < 50.0f)
        return;

    static const char* const kNames[] = {"C",  "C#", "D",  "D#", "E",  "F",
                                         "F#", "G",  "G#", "A",  "A#", "B"};
    const float reference = valueOf(device_, Tuner::kReferenceSlot, 440.0f);
    const auto text = ActiveTheme::getColour(ActiveTheme::TEXT_PRIMARY);
    const auto dim = ActiveTheme::getColour(ActiveTheme::TEXT_SECONDARY);
    const auto accent = ActiveTheme::getColour(ActiveTheme::ACCENT_PRIMARY);
    const auto inTune = ActiveTheme::getColour(ActiveTheme::ACCENT_POSITIVE);

    auto top = area.removeFromTop(area.getHeight() * 0.55f);
    if (hz_ <= 0.0f) {
        g.setColour(dim);
        g.setFont(FontManager::getInstance().getUIFont(14.0f));
        g.drawText("-", top, juce::Justification::centred);
        return;
    }
    const float midi = 69.0f + 12.0f * std::log2(hz_ / reference);
    const int nearest = static_cast<int>(std::round(midi));
    const float cents = (midi - static_cast<float>(nearest)) * 100.0f;
    const bool close = std::abs(cents) < 5.0f;

    g.setColour(close ? inTune : text);
    g.setFont(FontManager::getInstance().getUIFont(juce::jmin(34.0f, top.getHeight())));
    g.drawText(juce::String(kNames[((nearest % 12) + 12) % 12]) + juce::String(nearest / 12 - 1),
               top, juce::Justification::centred);
    g.setFont(FontManager::getInstance().getUIFont(10.0f));
    g.setColour(dim);
    g.drawText(juce::String(hz_, 1) + " Hz", top, juce::Justification::topRight);
    g.drawText((cents >= 0.0f ? "+" : "") + juce::String(juce::roundToInt(cents)) + " ct", top,
               juce::Justification::topLeft);

    // The needle: a scale from -50 to +50 cents, centre marked.
    auto scale = area.reduced(4.0f, 6.0f);
    const float y = scale.getCentreY();
    g.setColour(ActiveTheme::getColour(ActiveTheme::BORDER).withAlpha(0.6f));
    g.drawHorizontalLine(static_cast<int>(y), scale.getX(), scale.getRight());
    for (int c = -50; c <= 50; c += 10) {
        const float x =
            scale.getCentreX() + scale.getWidth() * 0.5f * static_cast<float>(c) / 50.0f;
        const float h = c == 0 ? scale.getHeight() * 0.5f : scale.getHeight() * 0.2f;
        g.drawVerticalLine(static_cast<int>(x), y - h, y + h);
    }
    const float x =
        scale.getCentreX() + scale.getWidth() * 0.5f * juce::jlimit(-50.0f, 50.0f, cents) / 50.0f;
    g.setColour(close ? inTune : accent);
    g.fillRect(juce::Rectangle<float>(4.0f, scale.getHeight()).withCentre({x, y}));
}

const CompiledPresentationSpec& getMagdaTunerPresentation() {
    static const CompiledPresentationSpec kSpec{
        .pluginId = Tuner::xmlTypeName,
        .layoutCellCount = Tuner::kHostSlotCount,
        .layoutCellsPerRow = 2,
        .createPanel = [](juce::String pluginId) -> std::unique_ptr<CompiledDevicePanel> {
            return std::make_unique<CompiledTunerView>(pluginId);
        },
        .faceplateWidth = 240,
    };
    return kSpec;
}

}  // namespace magda::daw::ui
