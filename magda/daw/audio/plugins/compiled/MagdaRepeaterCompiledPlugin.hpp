// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/Repeater.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaRepeaterCompiledPlugin = CompiledEffectPlugin<devices::faust::Repeater>;

}  // namespace magda::daw::audio::compiled
