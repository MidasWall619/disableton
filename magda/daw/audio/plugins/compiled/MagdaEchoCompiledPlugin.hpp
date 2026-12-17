// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/Echo.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaEchoCompiledPlugin = CompiledEffectPlugin<devices::faust::Echo>;

}  // namespace magda::daw::audio::compiled
