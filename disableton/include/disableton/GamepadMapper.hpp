#pragma once

#include "disableton/GamepadMidi.hpp"

/**
 * @file GamepadMapper.hpp
 * @brief The Controller Buttons window (Android): choose what each controller button does.
 */
namespace disableton::gamepad {

ButtonMap currentButtonMap();

/// Takes effect at once and is kept for the next launch.
void applyButtonMap(const ButtonMap& map);

void showButtonMapper();

}  // namespace disableton::gamepad
