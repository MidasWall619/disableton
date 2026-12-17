// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/Looper.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaLooperCompiledPlugin = CompiledEffectPlugin<devices::faust::Looper>;

}  // namespace magda::daw::audio::compiled
