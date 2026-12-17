// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/Resonators.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaResonatorsCompiledPlugin = CompiledEffectPlugin<devices::faust::Resonators>;

}  // namespace magda::daw::audio::compiled
