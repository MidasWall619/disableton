#pragma once

/**
 * @file SecondScreen.hpp
 * @brief A second display (the AYN Thor's bottom screen) shows the mixer or a file browser (Android).
 */
namespace disableton::secondscreen {

/// Starts watching for the second display; it fills once the engine is up.
void start();
void stop();

/// Swaps the bottom screen between the mixer and the file browser.
void toggleMixerAndBrowser();

}  // namespace disableton::secondscreen
