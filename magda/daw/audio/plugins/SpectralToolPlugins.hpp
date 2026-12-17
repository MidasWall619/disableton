// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: Freeze and Vocoder in the app, through the SDK adapter.

#pragma once

#include <memory>

#include "devices/spectral/SpectralTools.hpp"
#include "plugins/SdkDeviceAdapter.hpp"

namespace magda::daw::audio {

template <class Tool> class SpectralToolPlugin : public SdkDeviceAdapter {
  public:
    SpectralToolPlugin() : SdkDeviceAdapter(std::make_unique<Tool>()) {}

    static constexpr const char* xmlTypeName = Tool::xmlTypeName;
};

using FreezePlugin = SpectralToolPlugin<devices::spectral::Freeze>;
using VocoderPlugin = SpectralToolPlugin<devices::spectral::Vocoder>;

}  // namespace magda::daw::audio
