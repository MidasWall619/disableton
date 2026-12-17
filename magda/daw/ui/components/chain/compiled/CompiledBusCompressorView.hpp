// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Bus Compressor's faceplate, a gain-reduction meter.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "compiled/CompiledPluginPresentation.hpp"
#include "core/DeviceInfo.hpp"
#include "plugins/compiled/MagdaBusCompressorCompiledPlugin.hpp"

namespace magda::daw::ui {

/**
 * @brief A horizontal gain-reduction meter, 0 to 20 dB, that falls from the right as the
 *        Bus Compressor works, with the deepest recent reduction held as a tick.
 */
class CompiledBusCompressorView final : public juce::Component,
                                        public CompiledDevicePanel,
                                        private juce::Timer {
  public:
    explicit CompiledBusCompressorView(juce::String pluginId);

    juce::Component& component() override {
        return *this;
    }
    void updateFromDevice(const magda::DeviceInfo&) override {}
    void bindDevice(std::shared_ptr<magda::daw::audio::MagdaDevice> device) override;
    void setOnParameterChanged(std::function<void(int, float)>) override {}
    int preferredHeight() const override {
        return 90;
    }

    void paint(juce::Graphics& g) override;

  private:
    void timerCallback() override;

    std::shared_ptr<magda::daw::audio::compiled::MagdaBusCompressorCompiledPlugin> plugin_;
    float smoothedReductionDb_ = 0.0f;
    float heldReductionDb_ = 0.0f;
    int holdTicks_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompiledBusCompressorView)
};

}  // namespace magda::daw::ui
