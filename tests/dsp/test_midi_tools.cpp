// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the MIDI tools, JUCE-free.

#include <catch2/catch_test_macros.hpp>
#include <vector>

#include "devices/midi/MidiTools.hpp"

namespace {

namespace midi = magda::devices::midi;
using magda::sdk::MidiEvent;

struct Input final : magda::sdk::MidiInput {
    std::vector<MidiEvent> events;
    bool panic = false;
    int size() const override {
        return static_cast<int>(events.size());
    }
    const MidiEvent& event(int index) const override {
        return events[static_cast<size_t>(index)];
    }
    bool isAllNotesOff() const override {
        return panic;
    }
};

struct Output final : magda::sdk::MidiOutput {
    std::vector<MidiEvent> events;
    bool panic = false;
    bool addEvent(const MidiEvent& event) override {
        events.push_back(event);
        return true;
    }
    void setAllNotesOff(bool allNotesOff) override {
        panic = allNotesOff;
    }
};

struct Rig {
    midi::MidiTool& tool;
    std::vector<float> left, right;
    float* channels[2];
    std::int64_t blocks = 0;

    explicit Rig(midi::MidiTool& t) : tool(t), left(256), right(256) {
        channels[0] = left.data();
        channels[1] = right.data();
        tool.prepare({.sampleRate = 48000.0, .maximumBlockSize = 256});
    }

    std::vector<MidiEvent> run(std::vector<MidiEvent> events, int samples = 256) {
        Input in;
        in.events = std::move(events);
        Output out;
        magda::sdk::ProcessContext context;
        context.audio = magda::BufferView(channels, 2, samples);
        context.midiIn = &in;
        context.midiOut = &out;
        tool.process(context);
        return out.events;
    }

    void set(int slot, float real) {
        tool.setParameterValue(slot,
                               magda::sdk::realToNormalized(
                                   real, magda::sdk::domainOf(tool.parameterDescriptor(slot))));
    }
};

MidiEvent on(int note, int velocity = 100, int sample = 0) {
    return MidiEvent::noteOn(1, note, velocity, sample);
}

MidiEvent off(int note, int sample = 0) {
    return MidiEvent::noteOff(1, note, 0, sample);
}

}  // namespace

TEST_CASE("Transpose moves notes and keeps each note-off with its note", "[midi][disableton]") {
    midi::Transpose tool;
    Rig rig(tool);
    rig.set(midi::Transpose::kShift, 7.0f);
    auto out = rig.run({on(60)});
    REQUIRE(out.size() == 1);
    CHECK(out[0].isNoteOn());
    CHECK(out[0].noteNumber() == 67);

    // The shift changes while the key is down; the key's release still ends 67.
    rig.set(midi::Transpose::kShift, -12.0f);
    out = rig.run({off(60)});
    REQUIRE(out.size() == 1);
    CHECK(out[0].isNoteOff());
    CHECK(out[0].noteNumber() == 67);

    // Outside the range, Block drops the note and its release.
    rig.set(midi::Transpose::kLowest, 48.0f);
    rig.set(midi::Transpose::kHighest, 72.0f);
    rig.set(midi::Transpose::kOutside, 0.0f);
    CHECK(rig.run({on(30), off(30, 10)}).empty());

    // Other messages pass through.
    out = rig.run({MidiEvent::controller(1, 64, 127, 5)});
    REQUIRE(out.size() == 1);
    CHECK(out[0].isController());
}

TEST_CASE("Scale snaps notes onto the scale and walks by its steps", "[midi][disableton]") {
    // C major: C# snaps to C (nearest, a tie goes down), up to D, F# to F or G by snap.
    CHECK(midi::Scale::map(61, 0, 0, 0, 0) == 60);
    CHECK(midi::Scale::map(61, 0, 0, 1, 0) == 62);
    CHECK(midi::Scale::map(66, 0, 0, 2, 0) == 65);
    CHECK(midi::Scale::map(64, 0, 0, 0, 0) == 64);
    // Two steps up from E in C major is G; from B, one step up is the next C.
    CHECK(midi::Scale::map(64, 0, 0, 0, 2) == 67);
    CHECK(midi::Scale::map(59, 0, 0, 0, 1) == 60);
    // A minor pentatonic from A (root 9): A C D E G; three steps down from A3 (57) is D3 (50).
    CHECK(midi::Scale::map(57, 9, 10, 0, -3) == 50);
    // Below middle C octaves count down correctly.
    CHECK(midi::Scale::map(1, 0, 0, 2, 0) == 0);

    // Two keys landing on one note hold it until both are up.
    midi::Scale tool;
    Rig rig(tool);
    auto out = rig.run({on(60), on(61, 90, 4)});
    REQUIRE(out.size() == 3);  // on 60, restrike: off 60, on 60
    out = rig.run({off(60)});
    CHECK(out.empty());
    out = rig.run({off(61)});
    REQUIRE(out.size() == 1);
    CHECK(out[0].isNoteOff());
    CHECK(out[0].noteNumber() == 60);
}

TEST_CASE("Velocity maps, curves and fixes how hard notes play", "[midi][disableton]") {
    midi::Velocity tool;
    CHECK(tool.shape(100) == 100);
    Rig rig(tool);
    rig.set(midi::Velocity::kOutLow, 40.0f);
    rig.set(midi::Velocity::kOutHigh, 80.0f);
    CHECK(tool.shape(1) == 40);
    CHECK(tool.shape(127) == 80);
    rig.set(midi::Velocity::kCurve, 1.0f);
    CHECK(tool.shape(64) > 60);  // lifted above the straight line's 60
    rig.set(midi::Velocity::kFixed, 1.0f);
    auto out = rig.run({on(60, 10)});
    REQUIRE(out.size() == 1);
    CHECK(out[0].velocity() == 80);
}

TEST_CASE("Note Length ends notes itself, from the press or the release", "[midi][disableton]") {
    midi::NoteLength tool;
    Rig rig(tool);
    rig.set(midi::NoteLength::kTime, 20.0f);  // 960 samples at 48 kHz
    auto out = rig.run({on(60, 100, 16)});
    REQUIRE(out.size() == 1);
    CHECK(rig.run({off(60, 3)}).empty());  // the key's release is ignored
    CHECK(rig.run({}).empty());
    out = rig.run({});
    REQUIRE(out.size() == 1);
    CHECK(out[0].isNoteOff());
    CHECK(out[0].sample == 16 + 960 - 768);

    rig.set(midi::NoteLength::kTrigger, 1.0f);
    CHECK(rig.run({on(62)}).empty());
    out = rig.run({off(62, 8)});
    REQUIRE(out.size() == 1);
    CHECK(out[0].isNoteOn());
    CHECK(out[0].velocity() == 100);
}

TEST_CASE("Random moves some notes by whole steps and can skip", "[midi][disableton]") {
    midi::Random tool;
    Rig rig(tool);
    rig.set(midi::Random::kChance, 1.0f);
    rig.set(midi::Random::kChoices, 2.0f);
    rig.set(midi::Random::kStep, 12.0f);
    rig.set(midi::Random::kDirection, 0.0f);
    for (int i = 0; i < 50; ++i) {
        auto out = rig.run({on(60)});
        REQUIRE(out.size() == 1);
        const int note = out[0].noteNumber();
        CHECK((note == 72 || note == 84));
        out = rig.run({off(60)});
        REQUIRE(out.size() == 1);
        CHECK(out[0].noteNumber() == note);
    }
    rig.set(midi::Random::kSkip, 1.0f);
    CHECK(rig.run({on(60), off(60, 10)}).empty());
}

TEST_CASE("A panic ends every note a tool holds", "[midi][disableton]") {
    midi::Transpose tool;
    Rig rig(tool);
    rig.run({on(60), on(64)});
    Input in;
    in.panic = true;
    Output out;
    magda::sdk::ProcessContext context;
    context.audio = magda::BufferView(rig.channels, 2, 64);
    context.midiIn = &in;
    context.midiOut = &out;
    tool.process(context);
    CHECK(out.events.size() == 2);
    CHECK(out.panic);
}
