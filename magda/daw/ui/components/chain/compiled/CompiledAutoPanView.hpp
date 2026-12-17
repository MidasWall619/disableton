// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Auto Pan's faceplate.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "compiled/CompiledPluginPresentation.hpp"
#include "core/DeviceInfo.hpp"
#include "plugins/compiled/MagdaAutoPanCompiledPlugin.hpp"

namespace magda::daw::ui {

/**
 * @brief Draws each side's level over two cycles of the LFO, the left above the right.
 */
class CompiledAutoPanView final : public juce::Component, public CompiledDevicePanel {
  public:
    explicit CompiledAutoPanView(juce::String pluginId);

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
    magda::DeviceInfo device_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompiledAutoPanView)
};

}  // namespace magda::daw::ui
