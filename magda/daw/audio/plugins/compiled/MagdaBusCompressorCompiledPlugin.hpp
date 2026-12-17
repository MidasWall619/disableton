// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/BusCompressor.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaBusCompressorCompiledPlugin = CompiledEffectPlugin<devices::faust::BusCompressor>;

}  // namespace magda::daw::audio::compiled
