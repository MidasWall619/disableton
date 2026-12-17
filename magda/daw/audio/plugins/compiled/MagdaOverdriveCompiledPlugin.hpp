// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "devices/faust/effects/Overdrive.hpp"
#include "plugins/compiled/CompiledEffectPlugin.hpp"

namespace magda::daw::audio::compiled {

using MagdaOverdriveCompiledPlugin = CompiledEffectPlugin<devices::faust::Overdrive>;

}  // namespace magda::daw::audio::compiled
