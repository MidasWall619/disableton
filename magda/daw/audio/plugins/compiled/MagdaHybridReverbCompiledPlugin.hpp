// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/HybridReverb.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaHybridReverbCompiledPlugin = CompiledEffectPlugin<devices::faust::HybridReverb>;

}  // namespace magda::daw::audio::compiled
