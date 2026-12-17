// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/AutoPan.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaAutoPanCompiledPlugin = CompiledEffectPlugin<devices::faust::AutoPan>;

}  // namespace magda::daw::audio::compiled
