#include <jni.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "core/SelectionManager.hpp"
#include "core/TrackManager.hpp"
#include "disableton/SecondScreen.hpp"
#include "ui/components/tracks/FileDropImport.hpp"
#include "ui/panels/content/MediaExplorerContent.hpp"
#include "ui/state/TimelineController.hpp"
#include "ui/views/MixerView.hpp"

namespace disableton::secondscreen {
namespace {

/// The FrameLayout Java put on the second display (JNI global ref), or null.
jobject host = nullptr;
JavaVM* javaVm = nullptr;

/// Audio or MIDI onto the first selected track (a new track when none) at the edit cursor.
void loadAtCursor(const juce::File& file) {
    const auto& tracks = magda::SelectionManager::getInstance().getSelectedTracks();
    const auto track = tracks.empty() ? magda::INVALID_TRACK_ID : *tracks.begin();
    double beat = 0.0;
    if (auto* timeline = magda::TimelineController::getCurrent())
        beat = timeline->getState().playhead.editPositionBeats;
    magda::importClipFiles(juce::StringArray(file.getFullPathName()), track, beat);
}

class BottomScreen : public juce::Component {
  public:
    explicit BottomScreen(magda::AudioEngine* engine) : mixer_(engine) {
        setOpaque(true);
        browser_.setAudioEngine(engine);
        browser_.onFileChosen = loadAtCursor;
        addAndMakeVisible(mixer_);
        addChildComponent(browser_);
    }

    void toggle() {
        showingBrowser_ = !showingBrowser_;
        mixer_.setVisible(!showingBrowser_);
        browser_.setVisible(showingBrowser_);
        if (showingBrowser_)
            browser_.onActivated();
        else
            browser_.onDeactivated();
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(findColour(juce::ResizableWindow::backgroundColourId));
    }

    void resized() override {
        mixer_.setBounds(getLocalBounds());
        browser_.setBounds(getLocalBounds());
    }

  private:
    magda::MixerView mixer_;
    magda::daw::ui::MediaExplorerContent browser_;
    bool showingBrowser_ = false;
};

std::unique_ptr<BottomScreen>& screen() {
    static std::unique_ptr<BottomScreen> instance;
    return instance;
}

void dropHost() {
    screen().reset();
    if (host != nullptr) {
        JNIEnv* env = nullptr;
        if (javaVm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_OK)
            env->DeleteGlobalRef(host);
        host = nullptr;
    }
}

/// Fills the second display once both it and the engine exist.
class Watcher : public juce::Timer {
  public:
    Watcher() {
        startTimer(500);
    }

    void timerCallback() override {
        auto* engine = magda::TrackManager::getInstance().getAudioEngine();
        if (host == nullptr || engine == nullptr || screen() != nullptr)
            return;
        screen() = std::make_unique<BottomScreen>(engine);
        screen()->setBounds(0, 0, 400, 400);
        screen()->addToDesktop(0, host);
        screen()->setVisible(true);
    }
};

std::unique_ptr<Watcher>& watcher() {
    static std::unique_ptr<Watcher> instance;
    return instance;
}

}  // namespace

void start() {
    watcher() = std::make_unique<Watcher>();
}

void stop() {
    watcher().reset();
    dropHost();
}

void toggleMixerAndBrowser() {
    if (screen() != nullptr)
        screen()->toggle();
}

void setHost(JNIEnv* env, jobject newHost) {
    env->GetJavaVM(&javaVm);
    dropHost();
    if (newHost != nullptr)
        host = env->NewGlobalRef(newHost);
}

}  // namespace disableton::secondscreen

extern "C" {

/// Java's FrameLayout on the second display, or null once it goes. Called on the UI thread,
/// which is JUCE's message thread.
JNIEXPORT void JNICALL Java_com_disableton_app_GamepadActivity_secondScreenHost(JNIEnv* env,
                                                                                jclass,
                                                                                jobject host) {
    disableton::secondscreen::setHost(env, host);
}

}  // extern "C"
