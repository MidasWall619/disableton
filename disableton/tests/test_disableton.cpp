// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton's own checks: our name, what we switch off, and Live's keys.

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

#include "disableton/AbletonPlugins.hpp"
#include "disableton/Automation.hpp"
#include "disableton/BeatsStretcher.hpp"
#include "disableton/Disableton.hpp"
#include "disableton/Layout.hpp"
#include "disableton/LiveKeymap.hpp"
#include "disableton/SoundBoard.hpp"
#include "disableton/StartingSong.hpp"
#include "disableton/TrackActivators.hpp"
#include "magda/daw/core/AutomationManager.hpp"
#include "magda/daw/core/ClipManager.hpp"
#include "magda/daw/core/Config.hpp"
#include "magda/daw/core/TimeStretchModes.hpp"
#include "magda/daw/core/TrackManager.hpp"
#include "magda/daw/core/TrackPropertyCommands.hpp"
#include "magda/daw/core/UndoManager.hpp"
#include "magda/daw/core/UpdateChecker.hpp"
#include "magda/daw/engine/AudioEngine.hpp"
#include "magda/daw/engine/host/EngineHost.hpp"
#include "magda/daw/extensions/Extension.hpp"
#include "magda/daw/project/ProjectManager.hpp"
#include "magda/daw/ui/panels/state/PanelState.hpp"

using namespace magda;

namespace {

juce::ApplicationCommandInfo infoWithKeys(juce::CommandID command,
                                          std::initializer_list<juce::KeyPress> keys) {
    juce::ApplicationCommandInfo info(command);
    for (const auto& key : keys)
        info.addDefaultKeypress(key.getKeyCode(), key.getModifiers());
    return info;
}

/** @brief Fresh tracks and undo history, and Cmd (Ctrl) held or not, for one test. */
class TrackFixture {
  public:
    explicit TrackFixture(bool commandHeld = false) {
        TrackManager::getInstance().clearAllTracks();
        UndoManager::getInstance().clearHistory();
        juce::ModifierKeys::currentModifiers =
            commandHeld ? juce::ModifierKeys(juce::ModifierKeys::commandModifier)
                        : juce::ModifierKeys();
    }
    ~TrackFixture() {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
        UndoManager::getInstance().clearHistory();
        TrackManager::getInstance().clearAllTracks();
    }
    static bool soloed(TrackId id) {
        return TrackManager::getInstance().getTrack(id)->soloed;
    }
    static bool armed(TrackId id) {
        return TrackManager::getInstance().getTrack(id)->recordArmed;
    }
    static void solo(TrackId id, bool on = true) {
        UndoManager::getInstance().executeCommand(std::make_unique<SetTrackSoloCommand>(id, on));
    }
};

}  // namespace

TEST_CASE("Soloing a track turns the other solos off, as in Live", "[disableton][tracks]") {
    TrackFixture fixture;
    auto& tm = TrackManager::getInstance();
    const auto a = tm.createTrack("A");
    const auto b = tm.createTrack("B");
    const auto c = tm.createTrack("C");

    TrackFixture::solo(a);
    TrackFixture::solo(b);
    CHECK_FALSE(TrackFixture::soloed(a));
    CHECK(TrackFixture::soloed(b));
    CHECK_FALSE(TrackFixture::soloed(c));

    SECTION("Undo brings the earlier solo back") {
        UndoManager::getInstance().undo();
        CHECK(TrackFixture::soloed(a));
        CHECK_FALSE(TrackFixture::soloed(b));
        UndoManager::getInstance().redo();
        CHECK_FALSE(TrackFixture::soloed(a));
        CHECK(TrackFixture::soloed(b));
    }

    SECTION("Turning a solo off leaves the others alone") {
        TrackFixture::solo(b, false);
        CHECK_FALSE(TrackFixture::soloed(b));
        CHECK_FALSE(TrackFixture::soloed(a));
    }
}

TEST_CASE("Cmd-click adds to the solos", "[disableton][tracks]") {
    TrackFixture fixture(true);
    auto& tm = TrackManager::getInstance();
    const auto a = tm.createTrack("A");
    const auto b = tm.createTrack("B");

    TrackFixture::solo(a);
    TrackFixture::solo(b);
    CHECK(TrackFixture::soloed(a));
    CHECK(TrackFixture::soloed(b));
}

TEST_CASE("Arming a track disarms the others, Cmd adds", "[disableton][tracks]") {
    auto& tm = TrackManager::getInstance();

    SECTION("Without Cmd only one track stays armed") {
        TrackFixture fixture;
        const auto a = tm.createTrack("A");
        const auto b = tm.createTrack("B");
        tm.setTrackRecordArmed(a, true);
        tm.setTrackRecordArmed(b, true);
        CHECK_FALSE(TrackFixture::armed(a));
        CHECK(TrackFixture::armed(b));
        tm.setTrackRecordArmed(b, false);
        CHECK_FALSE(TrackFixture::armed(a));
    }

    SECTION("With Cmd both stay armed") {
        TrackFixture fixture(true);
        const auto a = tm.createTrack("A");
        const auto b = tm.createTrack("B");
        tm.setTrackRecordArmed(a, true);
        tm.setTrackRecordArmed(b, true);
        CHECK(TrackFixture::armed(a));
        CHECK(TrackFixture::armed(b));
    }
}

TEST_CASE("F1 to F8 count audio, MIDI and group tracks, not returns", "[disableton][tracks]") {
    TrackFixture fixture;
    auto& tm = TrackManager::getInstance();
    const auto first = tm.createTrack("First");
    tm.createTrack("Reverb", TrackType::Aux);
    const auto group = tm.createTrack("Drums", TrackType::Group);
    const auto second = tm.createTrack("Second");

    const auto tracks = disableton::activatorTracks(ViewMode::Arrange);
    CHECK(tracks == std::vector<TrackId>{first, group, second});
}

TEST_CASE("Moving an automated control overrides it until re-enabled", "[disableton][automation]") {
    TrackFixture fixture;
    auto& automation = AutomationManager::getInstance();
    automation.clearAll();
    const auto trackId = TrackManager::getInstance().createTrack("T");
    AutomationTarget target;
    target.kind = ControlTarget::Kind::TrackVolume;
    target.devicePath = ChainNodePath::trackLevel(trackId);
    const auto laneId = automation.createLane(target, AutomationLaneType::Absolute);
    const auto now = AutomationManager::getCurrentTargetValue(target);
    REQUIRE(now.has_value());
    const auto state = [&] { return automation.getLane(laneId)->authorityState; };

    SECTION("A click that moves nothing leaves the automation playing") {
        automation.setTouchBaseline(target, *now);
        automation.beginTargetGesture(target);
        automation.endTargetGesture(target);
        CHECK(state() == AutomationAuthorityState::Reading);
    }

    SECTION("A move overrides; Re-Enable Automation brings it back") {
        automation.setTouchBaseline(target, *now > 0.5 ? *now - 0.25 : *now + 0.25);
        automation.beginTargetGesture(target);
        automation.endTargetGesture(target);
        CHECK(state() == AutomationAuthorityState::Disabled);
        CHECK(automation.getVisualState(target) == AutomationVisualState::Overridden);
        CHECK(disableton::anyAutomationOverridden());

        CHECK(disableton::reEnableAutomation() == 1);
        CHECK(state() == AutomationAuthorityState::Reading);
        CHECK_FALSE(disableton::anyAutomationOverridden());
    }

    SECTION("Recording in Write mode never overrides") {
        automation.setAutomationMode(AutomationMode::Write);
        automation.setTouchBaseline(target, *now > 0.5 ? *now - 0.25 : *now + 0.25);
        automation.beginTargetGesture(target);
        automation.endTargetGesture(target);
        CHECK(state() == AutomationAuthorityState::Reading);
        automation.setAutomationMode(AutomationMode::Off);
    }
    automation.clearTouchBaseline(target);
    automation.clearAll();
}

TEST_CASE("A session clip can use Live's Gate launch mode", "[disableton][clips]") {
    TrackFixture fixture;
    auto& clips = ClipManager::getInstance();
    clips.clearAllClips();
    const auto trackId = TrackManager::getInstance().createTrack("T");
    const auto clipId = clips.createMidiClipBeats(trackId, 0.0, 4.0, ClipView::Session);

    CHECK(juce::String(getLaunchModeName(LaunchMode::Gate)) == "Gate");
    clips.setClipLaunchMode(clipId, LaunchMode::Gate);
    CHECK(clips.getClip(clipId)->launchMode == LaunchMode::Gate);
    // Saved as 2, after MAGDA's Trigger (0) and Toggle (1), which keep their numbers.
    CHECK(static_cast<int>(LaunchMode::Gate) == 2);
    CHECK(static_cast<int>(LaunchMode::Toggle) == 1);
    clips.clearAllClips();
}

namespace {

/// A drum-like loop: a sharp decaying hit every @p spacing samples.
juce::AudioBuffer<float> drumLoop(int length, int spacing, double sampleRate) {
    juce::AudioBuffer<float> loop(2, length);
    loop.clear();
    juce::Random random(42);
    for (int start = 0; start < length; start += spacing)
        for (int i = 0; i < spacing && start + i < length; ++i) {
            const auto envelope = std::exp(-static_cast<float>(i) / (0.03f * sampleRate));
            const auto tone =
                std::sin(2.0 * juce::MathConstants<double>::pi * 180.0 * i / sampleRate);
            const auto value = envelope * (0.6f * static_cast<float>(tone) +
                                           0.3f * (random.nextFloat() * 2.0f - 1.0f));
            loop.setSample(0, start + i, value);
            loop.setSample(1, start + i, value);
        }
    return loop;
}

/// Plays @p source through Beats at @p rate the way a voice drives a stretcher, cell by cell.
juce::AudioBuffer<float> playBeats(const juce::AudioBuffer<float>& source, double rate,
                                   int outputLength, double sampleRate) {
    magda::engine::StretchSetup setup;
    setup.mode = disableton::kBeatsStretchMode;
    setup.sampleRate = sampleRate;
    setup.nominalRate = rate;
    setup.peakRate = rate;
    disableton::BeatsClipStretcher beats(setup);
    const auto latency = beats.outputLatencySamples();
    const auto heard = [&](std::int64_t out) {
        return std::min<std::int64_t>(static_cast<std::int64_t>(std::llround(out * rate)),
                                      source.getNumSamples());
    };

    const auto windowEnd = heard(latency);
    beats.primeFromWindow(
        juce::dsp::AudioBlock<const float>(source).getSubBlock(0, static_cast<size_t>(windowEnd)),
        rate);

    juce::AudioBuffer<float> output(2, outputLength);
    output.clear();
    constexpr int cell = magda::engine::kStretchCellSamples;
    for (int at = 0; at + cell <= outputLength; at += cell) {
        const auto from = heard(at + latency);
        const auto to = heard(at + latency + cell);
        auto in = juce::dsp::AudioBlock<const float>(source).getSubBlock(
            static_cast<size_t>(from), static_cast<size_t>(to - from));
        auto out = juce::dsp::AudioBlock<float>(output).getSubBlock(static_cast<size_t>(at),
                                                                    static_cast<size_t>(cell));
        beats.process(in, 0.0, rate, out);
    }
    return output;
}

/// Where each hit starts: the first sample past half the loudest, after a quiet stretch.
std::vector<int> hitStarts(const juce::AudioBuffer<float>& audio, double sampleRate) {
    const auto peak = audio.getMagnitude(0, 0, audio.getNumSamples());
    std::vector<int> starts;
    int quiet = 0;
    const auto quietNeeded = static_cast<int>(0.02 * sampleRate);
    for (int i = 0; i < audio.getNumSamples(); ++i) {
        const auto level = std::abs(audio.getSample(0, i));
        if (level > 0.5f * peak && quiet >= quietNeeded)
            starts.push_back(i);
        quiet = level < 0.05f * peak ? quiet + 1 : (level > 0.5f * peak ? 0 : quiet);
    }
    return starts;
}

}  // namespace

TEST_CASE("Beats warping keeps drum hits sharp and on time", "[disableton][beats]") {
    constexpr double sampleRate = 44100.0;
    constexpr int spacing = 11025;  // a hit every quarter second
    const auto loop = drumLoop(spacing * 16, spacing, sampleRate);
    const auto loopPeak = loop.getMagnitude(0, 0, loop.getNumSamples());

    for (const double speed : {0.8, 1.0, 1.25}) {
        CAPTURE(speed);
        // Speed is how fast the song runs against the file: 0.8 reads the file slower.
        const auto played =
            playBeats(loop, speed, static_cast<int>(spacing * 10 / speed), sampleRate);
        const auto starts = hitStarts(played, sampleRate);
        REQUIRE(starts.size() >= 8);

        const auto tolerance = static_cast<int>(0.003 * sampleRate);
        for (std::size_t hit = 1; hit < 8; ++hit) {
            CAPTURE(hit);
            const auto expected = static_cast<int>(std::lround(hit * spacing / speed));
            const auto found = *std::min_element(starts.begin(), starts.end(), [&](int a, int b) {
                return std::abs(a - expected) < std::abs(b - expected);
            });
            CHECK(std::abs(found - expected) <= tolerance);
            // Sharp: the hit reaches its full level within a few milliseconds, as in the file.
            const auto attack = static_cast<int>(0.004 * sampleRate);
            CHECK(played.getMagnitude(0, found, attack) >= 0.8f * loopPeak);
        }
    }
}

TEST_CASE("Beats is offered and saved as its own warp mode", "[disableton][beats]") {
    CHECK(disableton::kBeatsStretchMode != magda::time_stretch_mode::kDisabled);
    CHECK(disableton::kBeatsStretchMode != magda::time_stretch_mode::kSignalsmith);
    magda::engine::StretchSetup setup;
    setup.mode = disableton::kBeatsStretchMode;
    setup.nominalRate = 0.8;
    setup.peakRate = 0.8;
    auto stretcher = magda::engine::makeStretcher(setup);
    REQUIRE(stretcher != nullptr);
    CHECK(dynamic_cast<disableton::BeatsClipStretcher*>(stretcher.get()) != nullptr);

    setup.semitones = 3.0f;  // Beats can't transpose, so a pitch change keeps Signalsmith
    auto transposed = magda::engine::makeStretcher(setup);
    CHECK(dynamic_cast<disableton::BeatsClipStretcher*>(transposed.get()) == nullptr);
}

TEST_CASE("Disableton names itself through the edition", "[disableton]") {
    extensions::createExtensions();
    const auto& edition = extensions::currentEdition();
    CHECK(edition.productName == "Disableton");
    CHECK(edition.licenseUrl.toString(false).contains("disableton"));
    CHECK(edition.version.isNotEmpty());
    const auto ids = extensions::loadedExtensionIds();
    CHECK(std::ranges::contains(ids, juce::String("disableton")));
    extensions::destroyExtensions();
}

TEST_CASE("Disableton never checks for MAGDA updates", "[disableton]") {
    auto& config = Config::getInstance();
    const auto wasOn = config.getAutoCheckUpdates();
    const auto lastCheck = config.getLastUpdateCheckTimestamp();
    config.setAutoCheckUpdates(true);
    config.setLastUpdateCheckTimestamp(0);  // long overdue, so MAGDA would check now

    CHECK_FALSE(UpdateChecker::shouldAutoCheck());

    config.setAutoCheckUpdates(wasOn);
    config.setLastUpdateCheckTimestamp(lastCheck);
}

TEST_CASE("The AI chat panel is not in the default layout", "[disableton]") {
    using magda::daw::ui::PanelContentType;
    const auto states = magda::daw::ui::getDefaultPanelStates();
    for (const auto* panel : {&states.leftPanel, &states.rightPanel, &states.bottomPanel})
        CHECK_FALSE(panel->hasContentType(PanelContentType::AIChatConsole));
    const auto& inspectorSide = disableton::kBrowserOnLeft ? states.leftPanel : states.rightPanel;
    CHECK(inspectorSide.hasContentType(PanelContentType::Inspector));
}

TEST_CASE("Live's keys replace MAGDA's for the commands we list", "[disableton][keys]") {
    using namespace magda::CommandIDs;
    using K = juce::KeyPress;
    const int cmd = juce::ModifierKeys::commandModifier;

    SECTION("Tab switches Session and Arrangement") {
        auto toggle = infoWithKeys(toggleArrangeSession, {});
        disableton::applyLiveKeys(toggleArrangeSession, toggle);
        CHECK(toggle.defaultKeypresses.contains(K(K::tabKey, 0, 0)));

        auto cycle = infoWithKeys(cycleViewForward, {K(K::tabKey, 0, 0)});
        disableton::applyLiveKeys(cycleViewForward, cycle);
        CHECK(cycle.defaultKeypresses.isEmpty());
    }

    SECTION("F1 and F2 are freed for Live's track keys") {
        auto live = infoWithKeys(showLiveView, {K(K::F1Key, 0, 0)});
        disableton::applyLiveKeys(showLiveView, live);
        CHECK(live.defaultKeypresses.isEmpty());
    }

    SECTION("Cmd+L loops the selection, Cmd+U quantizes, F9 records") {
        auto loop =
            infoWithKeys(setLoopFromClip, {K('l', cmd | juce::ModifierKeys::shiftModifier, 0)});
        disableton::applyLiveKeys(setLoopFromClip, loop);
        CHECK(loop.defaultKeypresses.contains(K('l', cmd, 0)));

        auto quantize = infoWithKeys(quantizeSelection, {K('q', 0, 0)});
        disableton::applyLiveKeys(quantizeSelection, quantize);
        CHECK(quantize.defaultKeypresses.contains(K('u', cmd, 0)));
        CHECK_FALSE(quantize.defaultKeypresses.contains(K('q', 0, 0)));

        auto rec = infoWithKeys(record, {});
        disableton::applyLiveKeys(record, rec);
        CHECK(rec.defaultKeypresses.contains(K(K::F9Key, 0, 0)));
    }

    SECTION("Zoom and travel keys are Live's") {
        auto zoomInInfo = infoWithKeys(zoomIn, {K('h', 0, 0)});
        disableton::applyLiveKeys(zoomIn, zoomInInfo);
        CHECK(zoomInInfo.defaultKeypresses.contains(K('=', 0, 0)));
        CHECK_FALSE(zoomInInfo.defaultKeypresses.contains(K('h', 0, 0)));

        const std::pair<juce::CommandID, K> expected[] = {
            {zoomToSelection, K('z', 0, 0)},         {zoomBack, K('x', 0, 0)},
            {zoomToFitWidth, K('w', 0, 0)},          {goToStart, K(K::homeKey, 0, 0)},
            {goToEnd, K(K::endKey, 0, 0)},           {editCursorEarlier, K(K::leftKey, 0, 0)},
            {editCursorLater, K(K::rightKey, 0, 0)},
        };
        for (const auto& [command, key] : expected) {
            auto info = infoWithKeys(command, {});
            disableton::applyLiveKeys(command, info);
            CHECK(info.defaultKeypresses.contains(key));
        }
    }

    SECTION("Commands we don't list keep MAGDA's keys") {
        auto undoInfo = infoWithKeys(undo, {K('z', cmd, 0)});
        disableton::applyLiveKeys(undo, undoInfo);
        REQUIRE(undoInfo.defaultKeypresses.size() == 1);
        CHECK(undoInfo.defaultKeypresses[0] == K('z', cmd, 0));
    }

    SECTION("No key is given to two of our commands") {
        std::set<std::pair<int, int>> seen;
        for (const auto& binding : disableton::liveKeyBindings())
            for (const auto& key : binding.keys)
                CHECK(seen.insert({key.getKeyCode(), key.getModifiers().getRawFlags()}).second);
    }
}

TEST_CASE("The SoundBoard's Right Cmd arms automation", "[disableton][keys]") {
    const auto on = juce::MidiMessage::controllerEvent(1, 85, 127);
    const auto off = juce::MidiMessage::controllerEvent(1, 85, 0);
    CHECK(disableton::soundBoardAutomationArm("SoundBoard Instrument", on) == true);
    CHECK(disableton::soundBoardAutomationArm("SoundBoard Instrument", off) == false);
    CHECK_FALSE(disableton::soundBoardAutomationArm("Other Keyboard", on).has_value());
    CHECK_FALSE(disableton::soundBoardAutomationArm("SoundBoard Instrument",
                                                    juce::MidiMessage::controllerEvent(1, 1, 127))
                    .has_value());
}

TEST_CASE("A new project opens as our starting song", "[disableton][song]") {
    using magda::ProjectManager;
    auto& projects = ProjectManager::getInstance();
    auto& tracks = magda::TrackManager::getInstance();
    disableton::newProjectHook() = disableton::buildStartingSong;
    REQUIRE(projects.newProject(ProjectManager::UnsavedChangesPolicy::Discard));
    disableton::newProjectHook() = nullptr;

    std::vector<juce::String> names;
    for (const auto& track : tracks.getTracks())
        if (track.type == magda::TrackType::Media || track.type == magda::TrackType::Aux)
            names.push_back(track.name);
    CHECK(names ==
          std::vector<juce::String>{"Drums", "Bass", "Keys", "Audio", "A Reverb", "B Delay"});

    for (const auto& track : tracks.getTracks()) {
        if (track.type == magda::TrackType::Media) {
            CHECK(track.sends.size() == 2);
            for (const auto& send : track.sends)
                CHECK(send.level == 0.0f);
        }
        const bool ours =
            track.type == magda::TrackType::Media || track.type == magda::TrackType::Aux;
        if (ours && track.name != "Audio")
            CHECK(tracks.getChainElements(track.id).size() == 1);
    }
    CHECK_FALSE(projects.isDirty());
    CHECK_FALSE(magda::UndoManager::getInstance().canUndo());

    SECTION("Without the app's hook a new project stays empty") {
        REQUIRE(projects.newProject(ProjectManager::UnsavedChangesPolicy::Discard));
        CHECK(std::none_of(tracks.getTracks().begin(), tracks.getTracks().end(),
                           [](const auto& t) { return t.type == magda::TrackType::Media; }));
    }
}

namespace {

juce::File rehearsalDirectory() {
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                   .getChildFile("disableton_song_rehearsal");
    dir.deleteRecursively();
    dir.createDirectory();
    return dir;
}

void writeWav(const juce::File& file, const juce::AudioBuffer<float>& buffer, double rate) {
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
    auto writer = wav.createWriterFor(
        stream,
        juce::AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(2).withBitsPerSample(
            32));
    writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
}

juce::AudioBuffer<float> readWav(const juce::File& file) {
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr)
        return {};
    juce::AudioBuffer<float> buffer(static_cast<int>(reader->numChannels),
                                    static_cast<int>(reader->lengthInSamples));
    reader->read(&buffer, 0, buffer.getNumSamples(), 0, true, true);
    return buffer;
}

/// Exports the first eight beats the way File > Export does, and reads the file back.
juce::AudioBuffer<float> exportSong(const juce::File& destination) {
    magda::OfflineRenderRequest request;
    request.destination = destination;
    request.bitDepth = 32;
    request.sampleRate = 44100.0;
    request.range = {{0.0}, {8.0}};
    magda::daw::engine_host::EngineHost host;
    auto session = host.createOfflineRenderSession(false);
    auto task = session->createTask(request);
    if (task == nullptr || !task->run().success)
        return {};
    return readWav(destination);
}

struct SongShape {
    std::vector<juce::String> tracks;
    std::vector<std::pair<juce::String, int>> clips;  // track name, note count
    bool operator==(const SongShape&) const = default;
};

SongShape shapeOfSong() {
    auto& tracks = magda::TrackManager::getInstance();
    SongShape shape;
    for (const auto& track : tracks.getTracks())
        shape.tracks.push_back(track.name);
    for (const auto& clip : magda::ClipManager::getInstance().getArrangementClips()) {
        const auto* track = tracks.getTrack(clip.trackId);
        shape.clips.emplace_back(track ? track->name : "?",
                                 static_cast<int>(clip.midiNotes.size()));
    }
    return shape;
}

}  // namespace

TEST_CASE("A song made in the starting song exports, and reopens the same", "[disableton][song]") {
    using magda::ProjectManager;
    auto& projects = ProjectManager::getInstance();
    auto& tracks = magda::TrackManager::getInstance();
    auto& clips = magda::ClipManager::getInstance();
    const auto dir = rehearsalDirectory();

    disableton::newProjectHook() = disableton::buildStartingSong;
    REQUIRE(projects.newProject(ProjectManager::UnsavedChangesPolicy::Discard));
    disableton::newProjectHook() = nullptr;
    const auto named = [&](const juce::String& name) {
        for (const auto& track : tracks.getTracks())
            if (track.name == name)
                return track.id;
        return magda::INVALID_TRACK_ID;
    };

    // A bass line, a chord, and a drum loop at 100 bpm warped with Beats to the song's 120.
    const auto bassClip = clips.createMidiClipBeats(named("Bass"), 0.0, 8.0);
    for (int beat = 0; beat < 8; ++beat)
        clips.addMidiNote(
            bassClip,
            {.noteNumber = 36 + (beat % 2) * 7, .startBeat = double(beat), .lengthBeats = 0.5});
    const auto keysClip = clips.createMidiClipBeats(named("Keys"), 0.0, 8.0);
    for (const int note : {60, 64, 67})
        clips.addMidiNote(keysClip, {.noteNumber = note, .startBeat = 0.0, .lengthBeats = 4.0});
    const auto loopFile = dir.getChildFile("loop100.wav");
    const int spacing = 44100 * 60 / 100;
    writeWav(loopFile, drumLoop(spacing * 8, spacing, 44100.0), 44100.0);
    const auto drums =
        clips.createAudioClipBeats(named("Audio"), 0.0, 8.0, loopFile.getFullPathName());
    clips.setAutoTempo(drums, true, 100.0);
    clips.setTimeStretchMode(drums, disableton::kBeatsStretchMode);
    if (const auto* reverb = tracks.getTrack(named("A Reverb")))
        tracks.setSendLevel(named("Keys"), reverb->auxBusIndex, 0.5f);

    const auto before = exportSong(dir.getChildFile("before.wav"));
    REQUIRE(before.getNumSamples() > 0);
    CHECK(before.getRMSLevel(0, 0, before.getNumSamples()) > 0.01f);
    const auto shape = shapeOfSong();

    const auto songFile = dir.getChildFile("Rehearsal.mgd");
    REQUIRE(projects.saveProjectAs(songFile));
    const auto saved = projects.getCurrentProjectFile();
    REQUIRE(projects.newProject(ProjectManager::UnsavedChangesPolicy::Discard));
    REQUIRE(projects.loadProject(saved, nullptr, false));

    CHECK(shapeOfSong() == shape);
    const auto* reopened = clips.getClip(drums);
    REQUIRE(reopened != nullptr);
    REQUIRE_FALSE(reopened->events().empty());
    CHECK(reopened->events().front().timeStretchMode == disableton::kBeatsStretchMode);

    const auto after = exportSong(dir.getChildFile("after.wav"));
    REQUIRE(after.getNumSamples() == before.getNumSamples());
    float worst = 0.0f;
    for (int channel = 0; channel < before.getNumChannels(); ++channel)
        for (int i = 0; i < before.getNumSamples(); ++i)
            worst = std::max(worst,
                             std::abs(before.getSample(channel, i) - after.getSample(channel, i)));
    INFO("largest difference between the two exports: " << worst);
    CHECK(worst < 1.0e-4f);

    REQUIRE(projects.newProject(ProjectManager::UnsavedChangesPolicy::Discard));
}

namespace {
juce::MemoryBlock utf16Prefs(std::initializer_list<const char*> strings, bool oddOffset) {
    juce::MemoryBlock block;
    const unsigned char junk[] = {0x01, 0x00, 0x00, 0x00, 0x07};
    block.append(junk, oddOffset ? 5 : 4);
    for (const char* text : strings) {
        for (const char* c = text; *c != 0; ++c) {
            const unsigned char pair[] = {static_cast<unsigned char>(*c), 0};
            block.append(pair, 2);
        }
        block.append(junk, 4);
    }
    return block;
}
}  // namespace

TEST_CASE("Live's custom plug-in folders are read from its preferences", "[disableton]") {
    for (bool odd : {false, true}) {
        const auto paths = disableton::pathsInAbletonPreferences(
            utf16Prefs({"/Users/me/Plugins/VST3", "ShowBrowser", "C:\\VST3 Plugins"}, odd));
        CHECK(paths.contains("/Users/me/Plugins/VST3"));
        CHECK(paths.contains("C:\\VST3 Plugins"));
        CHECK_FALSE(paths.contains("ShowBrowser"));
    }
}

TEST_CASE("Only folders holding VST3s or Audio Units are added", "[disableton]") {
    const auto root = juce::File::createTempFile("disableton-plugins");
    REQUIRE(root.createDirectory());
    CHECK_FALSE(disableton::holdsPlugins(root));
    REQUIRE(root.getChildFile("Vendor/Synth.vst3").createDirectory());
    CHECK(disableton::holdsPlugins(root));
    CHECK(disableton::tooBroadToSearch(juce::File("/")));
    CHECK(disableton::tooBroadToSearch(juce::File("/Users")));
    CHECK_FALSE(disableton::tooBroadToSearch(root));
    root.deleteRecursively();
}
