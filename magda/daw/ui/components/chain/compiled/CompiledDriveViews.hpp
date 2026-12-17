// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Kit Bus's and the Overdrive's faceplate.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "compiled/CompiledPluginPresentation.hpp"
#include "core/DeviceInfo.hpp"

namespace magda::daw::ui {

/**
 * @brief Draws the shaper's curve, input across and output up, as Drive and the chosen shape
 *        bend it, with the shape's name above.
 */
class CompiledDriveCurveView final : public juce::Component, public CompiledDevicePanel {
  public:
    /// Where the device keeps its drive (0..1) and shape slots, and the drive's dB span.
    struct Layout {
        int driveSlot;
        int shapeSlot;
        float minDb;
        float maxDb;
        float defaultShape;
    };

    explicit CompiledDriveCurveView(Layout layout);

    juce::Component& component() override {
        return *this;
    }
    void updateFromDevice(const magda::DeviceInfo& device) override;
    void bindDevice(std::shared_ptr<magda::daw::audio::MagdaDevice>) override {}
    void setOnParameterChanged(std::function<void(int, float)>) override {}
    int preferredHeight() const override {
        return 120;
    }

    void paint(juce::Graphics& g) override;

  private:
    Layout layout_;
    magda::DeviceInfo device_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompiledDriveCurveView)
};

}  // namespace magda::daw::ui
