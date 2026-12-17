// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the MIDI tools in the app, each a devices::midi tool through the SDK adapter.

#pragma once

#include <memory>

#include "devices/midi/MidiTools.hpp"
#include "plugins/SdkDeviceAdapter.hpp"

namespace magda::daw::audio {

template <class Tool> class MidiToolPlugin : public SdkDeviceAdapter {
  public:
    MidiToolPlugin() : SdkDeviceAdapter(std::make_unique<Tool>()) {}

    static constexpr const char* xmlTypeName = Tool::xmlTypeName;
};

using TransposePlugin = MidiToolPlugin<devices::midi::Transpose>;
using ScalePlugin = MidiToolPlugin<devices::midi::Scale>;
using VelocityPlugin = MidiToolPlugin<devices::midi::Velocity>;
using NoteLengthPlugin = MidiToolPlugin<devices::midi::NoteLength>;
using RandomPlugin = MidiToolPlugin<devices::midi::Random>;

}  // namespace magda::daw::audio
