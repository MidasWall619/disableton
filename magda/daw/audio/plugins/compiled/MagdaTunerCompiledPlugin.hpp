// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/Tuner.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaTunerCompiledPlugin = CompiledEffectPlugin<devices::faust::Tuner>;

}  // namespace magda::daw::audio::compiled
