// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: Wavetable and String in the app, through the SDK adapter.

#pragma once

#include <memory>

#include "devices/synth/String.hpp"
#include "devices/synth/Wavetable.hpp"
#include "plugins/SdkDeviceAdapter.hpp"

namespace magda::daw::audio {

template <class Synth> class SynthPlugin : public SdkDeviceAdapter {
  public:
    SynthPlugin() : SdkDeviceAdapter(std::make_unique<Synth>()) {}

    static constexpr const char* xmlTypeName = Synth::xmlTypeName;
};

using WavetablePlugin = SynthPlugin<devices::synth::Wavetable>;
using StringPlugin = SynthPlugin<devices::synth::String>;

}  // namespace magda::daw::audio
