// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Tuner's faceplate.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "compiled/CompiledPluginPresentation.hpp"
#include "core/DeviceInfo.hpp"
#include "plugins/compiled/MagdaTunerCompiledPlugin.hpp"

namespace magda::daw::ui {

/**
 * @brief Shows the nearest note, big, and a needle for how many cents off it the sound is.
 */
class CompiledTunerView final : public juce::Component,
                                public CompiledDevicePanel,
                                private juce::Timer {
  public:
    explicit CompiledTunerView(juce::String pluginId);
    ~CompiledTunerView() override;

    juce::Component& component() override {
        return *this;
    }
    void updateFromDevice(const magda::DeviceInfo& device) override;
    void bindDevice(std::shared_ptr<magda::daw::audio::MagdaDevice> device) override;
    void setOnParameterChanged(std::function<void(int, float)>) override {}
    int preferredHeight() const override {
        return 120;
    }

    void paint(juce::Graphics& g) override;

  private:
    void timerCallback() override;

    magda::DeviceInfo device_;
    std::shared_ptr<magda::daw::audio::compiled::MagdaTunerCompiledPlugin> plugin_;
    float hz_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompiledTunerView)
};

}  // namespace magda::daw::ui
