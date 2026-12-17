// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/KitBus.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaKitBusCompiledPlugin = CompiledEffectPlugin<devices::faust::KitBus>;

}  // namespace magda::daw::audio::compiled
