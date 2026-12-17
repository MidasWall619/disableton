#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
 * @file ModalCompat.hpp
 * @brief Stand-ins for JUCE's blocking dialogs where JUCE has none (Android: JUCE_MODAL_LOOPS_PERMITTED is 0).
 *
 * Elsewhere each one is the JUCE call it replaces. On Android a question takes its safe answer,
 * a message shows without waiting, and a progress window's work runs while the screen waits.
 */
namespace disableton::modal {

inline void message(juce::MessageBoxIconType icon, const juce::String& title,
                    const juce::String& text) {
#if JUCE_MODAL_LOOPS_PERMITTED
    juce::AlertWindow::showMessageBox(icon, title, text);
#else
    juce::AlertWindow::showMessageBoxAsync(icon, title, text);
#endif
}

/// Returns @p fallback where there is no way to wait for the answer.
inline bool okCancel(juce::MessageBoxIconType icon, const juce::String& title,
                     const juce::String& text, const juce::String& ok, const juce::String& cancel,
                     bool fallback = false) {
#if JUCE_MODAL_LOOPS_PERMITTED
    juce::ignoreUnused(fallback);
    return juce::AlertWindow::showOkCancelBox(icon, title, text, ok, cancel);
#else
    juce::ignoreUnused(icon, title, text, ok, cancel);
    return fallback;
#endif
}

/// 1, 2 or 0 as JUCE's showYesNoCancelBox; @p fallback where there is no way to wait.
inline int yesNoCancel(juce::MessageBoxIconType icon, const juce::String& title,
                       const juce::String& text, const juce::String& yes, const juce::String& no,
                       const juce::String& cancel, int fallback) {
#if JUCE_MODAL_LOOPS_PERMITTED
    juce::ignoreUnused(fallback);
    return juce::AlertWindow::showYesNoCancelBox(icon, title, text, yes, no, cancel);
#else
    juce::ignoreUnused(icon, title, text, yes, no, cancel);
    return fallback;
#endif
}

/// Lets pending repaints through for @p ms; a no-op where JUCE cannot run its loop from inside.
inline void flushRepaints(int ms) {
#if JUCE_MODAL_LOOPS_PERMITTED
    juce::MessageManager::getInstance()->runDispatchLoopUntil(ms);
#else
    juce::ignoreUnused(ms);
#endif
}

/// A ThreadWithProgressWindow's runThread(); false only when the user cancelled.
template <typename ProgressWindow>
bool runThread(ProgressWindow& window) {
#if JUCE_MODAL_LOOPS_PERMITTED
    return window.runThread();
#else
    window.startThread();
    window.waitForThreadToExit(-1);
    return true;
#endif
}

}  // namespace disableton::modal
