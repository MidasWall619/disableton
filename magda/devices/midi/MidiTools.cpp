// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/midi/MidiTools.hpp"

#include <algorithm>
#include <cmath>

namespace magda::devices::midi {

namespace {

std::string slug(std::string name) {
    for (auto& c : name)
        c = c == ' ' ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return name;
}

sdk::ParameterDescriptor number(std::string name, std::string unit, float lo, float hi, float def,
                                float step = 0.0f) {
    sdk::ParameterDescriptor d;
    d.name = std::move(name);
    d.unit = std::move(unit);
    d.minValue = lo;
    d.maxValue = hi;
    d.defaultValue = def;
    d.step = step;
    return d;
}

sdk::ParameterDescriptor percent(std::string name, float def) {
    auto d = number(std::move(name), "", 0.0f, 1.0f, def);
    d.displayFormat = sdk::DisplayFormat::Percent;
    return d;
}

sdk::ParameterDescriptor key(std::string name, float def) {
    auto d = number(std::move(name), "", 0.0f, 127.0f, def, 1.0f);
    d.displayFormat = sdk::DisplayFormat::MidiNote;
    return d;
}

sdk::ParameterDescriptor menu(std::string name, const std::vector<std::string>& labels, int def) {
    sdk::ParameterDescriptor d;
    d.name = std::move(name);
    d.scale = sdk::ParameterScale::Discrete;
    d.choices = sdk::choicesFromLabels(labels);
    d.minValue = 0.0f;
    d.maxValue = static_cast<float>(labels.size() - 1);
    d.defaultValue = static_cast<float>(def);
    return d;
}

constexpr int kNoteOffCapacity = 16 * 128;

}  // namespace

// ---------------------------------------------------------------------------------------------

MidiTool::MidiTool(std::string pluginId, std::string name,
                   std::vector<sdk::ParameterDescriptor> params)
    : pluginId_(std::move(pluginId)),
      name_(std::move(name)),
      descriptors_(std::move(params)),
      values_(descriptors_.size()) {
    for (size_t i = 0; i < descriptors_.size(); ++i) {
        auto& d = descriptors_[i];
        d.index = static_cast<int>(i);
        d.stableId = pluginId_ + "_" + slug(d.name);
        domains_.push_back(sdk::domainOf(d));
        values_[i].store(sdk::realToNormalized(d.defaultValue, domains_[i]),
                         std::memory_order_relaxed);
    }
}

sdk::DeviceProperties MidiTool::properties() const {
    // Forwarding: the tool writes every event itself, so the host adds no thru of the raw keys.
    return {.pluginId = pluginId_,
            .name = name_,
            .shortName = name_,
            .takesMidiInput = true,
            .producesMidi = true,
            .forwardsMidiInput = true};
}

void MidiTool::prepare(const sdk::PrepareContext& context) {
    sampleRate_ = context.sampleRate > 0.0 ? context.sampleRate : 48000.0;
    reset();
}

void MidiTool::reset() {
    clock_ = 0;
    for (auto& channel : keys_)
        channel.fill(KeyState{});
    for (auto& channel : sounding_)
        channel.fill(0);
}

sdk::ParameterDescriptor MidiTool::parameterDescriptor(int slot) const {
    return slot >= 0 && slot < parameterCount() ? descriptors_[static_cast<size_t>(slot)]
                                                : sdk::ParameterDescriptor{};
}

float MidiTool::parameterValue(int slot) const {
    return slot >= 0 && slot < parameterCount()
               ? values_[static_cast<size_t>(slot)].load(std::memory_order_relaxed)
               : 0.0f;
}

void MidiTool::setParameterValue(int slot, float normalized) {
    if (slot >= 0 && slot < parameterCount())
        values_[static_cast<size_t>(slot)].store(std::clamp(normalized, 0.0f, 1.0f),
                                                 std::memory_order_relaxed);
}

float MidiTool::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domains_[static_cast<size_t>(slot)]);
}

int MidiTool::choice(int slot) const {
    return static_cast<int>(std::lround(real(slot)));
}

float MidiTool::random() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return static_cast<float>(seed_ >> 8) * (1.0f / 16777216.0f);
}

double MidiTool::bpmOf(const sdk::ProcessContext& context) {
    const double bpm = context.tempoMap != nullptr
                           ? context.tempoMap->bpmAtSeconds(context.timelineStartSeconds)
                           : 120.0;
    return bpm > 1.0 ? bpm : 120.0;
}

void MidiTool::noteOn(sdk::MidiOutput& out, int channel, int note, int velocity,
                      std::int32_t sample, std::uint32_t source) {
    auto& count = sounding_[static_cast<size_t>(channel - 1)][static_cast<size_t>(note)];
    if (count > 0)  // already sounding from another key: restrike it
        out.addEvent(sdk::MidiEvent::noteOff(channel, note, 0, sample, 0.0f, source));
    out.addEvent(
        sdk::MidiEvent::noteOn(channel, note, std::clamp(velocity, 1, 127), sample, 0.0f, source));
    count = static_cast<std::uint8_t>(std::min(255, count + 1));
}

void MidiTool::noteOff(sdk::MidiOutput& out, int channel, int note, std::int32_t sample,
                       std::uint32_t source) {
    auto& count = sounding_[static_cast<size_t>(channel - 1)][static_cast<size_t>(note)];
    if (count == 0)
        return;
    if (--count == 0)
        out.addEvent(sdk::MidiEvent::noteOff(channel, note, 0, sample, 0.0f, source));
}

void MidiTool::startKey(sdk::MidiOutput& out, int channel, int key, int velocity,
                        std::int32_t sample, std::uint32_t source,
                        const sdk::ProcessContext& context) {
    auto& state = keys_[static_cast<size_t>(channel - 1)][static_cast<size_t>(key)];
    endKey(out, channel, key, sample, source);
    const auto played = onNoteOn(channel, key, velocity, context);
    if (played.note < 0 || played.note > 127)
        return;
    noteOn(out, channel, played.note, played.velocity, sample, source);
    state.outNote = played.note;
    state.velocity = played.velocity;
    state.endsAt = played.lengthSamples >= 0
                       ? clock_ + sample + std::max<std::int64_t>(1, played.lengthSamples)
                       : -1;
}

void MidiTool::endKey(sdk::MidiOutput& out, int channel, int key, std::int32_t sample,
                      std::uint32_t source) {
    auto& state = keys_[static_cast<size_t>(channel - 1)][static_cast<size_t>(key)];
    if (state.outNote < 0)
        return;
    noteOff(out, channel, state.outNote, sample, source);
    state.outNote = -1;
    state.endsAt = -1;
}

void MidiTool::releaseAll(sdk::MidiOutput& out, std::int32_t sample) {
    for (int channel = 1; channel <= 16; ++channel)
        for (int key = 0; key < 128; ++key) {
            endKey(out, channel, key, sample, 0);
            keys_[static_cast<size_t>(channel - 1)][static_cast<size_t>(key)].pressedVelocity = 0;
        }
}

void MidiTool::endDue(sdk::MidiOutput& out, std::int64_t until) {
    // In time order: the earliest due note first, until none is due by @p until.
    for (int guard = 0; guard < kNoteOffCapacity; ++guard) {
        std::int64_t earliest = until + 1;
        int dueChannel = -1, dueKey = -1;
        for (int channel = 0; channel < 16; ++channel)
            for (int key = 0; key < 128; ++key) {
                const auto& state = keys_[static_cast<size_t>(channel)][static_cast<size_t>(key)];
                if (state.outNote >= 0 && state.endsAt >= 0 && state.endsAt < earliest) {
                    earliest = state.endsAt;
                    dueChannel = channel;
                    dueKey = key;
                }
            }
        if (dueChannel < 0)
            return;
        endKey(out, dueChannel + 1, dueKey, static_cast<std::int32_t>(earliest - clock_), 0);
    }
}

void MidiTool::process(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    if (context.midiIn == nullptr || context.midiOut == nullptr) {
        clock_ += numSamples;
        return;
    }
    auto& out = *context.midiOut;
    const auto& in = *context.midiIn;

    if (in.isAllNotesOff()) {
        releaseAll(out, 0);
        out.setAllNotesOff(true);
    }

    for (int i = 0; i < in.size(); ++i) {
        const auto& event = in.event(i);
        const auto sample = std::clamp(event.sample, 0, std::max(0, numSamples - 1));
        endDue(out, clock_ + sample);

        if (event.isNoteOn()) {
            auto& state = keys_[static_cast<size_t>(event.channel() - 1)]
                               [static_cast<size_t>(event.noteNumber())];
            if (playsOnRelease()) {
                state.pressedVelocity = event.velocity();
            } else {
                startKey(out, event.channel(), event.noteNumber(), event.velocity(), sample,
                         event.sourceId, context);
            }
        } else if (event.isNoteOff()) {
            auto& state = keys_[static_cast<size_t>(event.channel() - 1)]
                               [static_cast<size_t>(event.noteNumber())];
            if (playsOnRelease()) {
                if (state.pressedVelocity > 0)
                    startKey(out, event.channel(), event.noteNumber(), state.pressedVelocity,
                             sample, event.sourceId, context);
                state.pressedVelocity = 0;
            } else if (state.endsAt < 0) {
                endKey(out, event.channel(), event.noteNumber(), sample, event.sourceId);
            }
        } else if (event.isController() && (event.data1() == 123 || event.data1() == 120)) {
            releaseAll(out, sample);
            out.addEvent(event);
        } else {
            out.addEvent(event);
        }
    }
    endDue(out, clock_ + numSamples - 1);
    clock_ += numSamples;
}

// ---------------------------------------------------------------------------------------------

Transpose::Transpose()
    : MidiTool(xmlTypeName, "Transpose",
               {number("Shift", "st", -48.0f, 48.0f, 0.0f, 1.0f), key("Lowest", 0.0f),
                key("Highest", 127.0f), menu("Outside", {"Block", "Pass"}, 1)}) {}

MidiTool::Played Transpose::onNoteOn(int, int note, int velocity, const sdk::ProcessContext&) {
    const int lowest = static_cast<int>(std::lround(real(kLowest)));
    const int highest = static_cast<int>(std::lround(real(kHighest)));
    const bool inside = note >= std::min(lowest, highest) && note <= std::max(lowest, highest);
    if (!inside)
        return choice(kOutside) == 1 ? Played{note, velocity} : Played{};
    return {note + static_cast<int>(std::lround(real(kShift))), velocity};
}

// ---------------------------------------------------------------------------------------------

namespace {

const std::vector<std::string> kScaleNames{"Major",
                                           "Minor",
                                           "Harmonic Minor",
                                           "Melodic Minor",
                                           "Dorian",
                                           "Phrygian",
                                           "Lydian",
                                           "Mixolydian",
                                           "Locrian",
                                           "Major Pentatonic",
                                           "Minor Pentatonic",
                                           "Blues",
                                           "Whole Tone",
                                           "Diminished",
                                           "Phrygian Dominant",
                                           "Hungarian Minor",
                                           "Hirajoshi",
                                           "Chromatic"};

const std::vector<std::vector<int>> kScaleIntervals{
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10},    {0, 2, 3, 5, 7, 8, 11},
    {0, 2, 3, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10},    {0, 1, 3, 5, 7, 8, 10},
    {0, 2, 4, 6, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10},    {0, 1, 3, 5, 6, 8, 10},
    {0, 2, 4, 7, 9},        {0, 3, 5, 7, 10},          {0, 3, 5, 6, 7, 10},
    {0, 2, 4, 6, 8, 10},    {0, 2, 3, 5, 6, 8, 9, 11}, {0, 1, 4, 5, 7, 8, 10},
    {0, 2, 3, 6, 7, 8, 11}, {0, 2, 3, 7, 8},           {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};

int floorDiv(int a, int b) {
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

}  // namespace

Scale::Scale()
    : MidiTool(xmlTypeName, "Scale",
               {menu("Root", {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0),
                menu("Scale", kScaleNames, 0), menu("Snap", {"Nearest", "Up", "Down"}, 0),
                number("Degrees", "", -14.0f, 14.0f, 0.0f, 1.0f)}) {}

const std::vector<int>& Scale::intervals(int scale) {
    return kScaleIntervals[static_cast<size_t>(
        std::clamp(scale, 0, static_cast<int>(kScaleIntervals.size()) - 1))];
}

int Scale::map(int note, int root, int scale, int snap, int degrees) {
    const auto& steps = intervals(scale);
    const int size = static_cast<int>(steps.size());
    const int relative = note - root;
    int octave = floorDiv(relative, 12);
    const int pitchClass = relative - octave * 12;

    // The degree at or below, and the one above (the next octave's root past the last).
    int below = 0;
    for (int i = 0; i < size; ++i)
        if (steps[static_cast<size_t>(i)] <= pitchClass)
            below = i;
    const int belowPc = steps[static_cast<size_t>(below)];
    const int abovePc = below + 1 < size ? steps[static_cast<size_t>(below + 1)] : 12;
    int degree = below;
    if (belowPc != pitchClass) {
        const bool up = snap == 1 || (snap == 0 && abovePc - pitchClass < pitchClass - belowPc);
        if (up)
            degree = below + 1;
    }
    degree += degrees + octave * size;
    octave = floorDiv(degree, size);
    degree -= octave * size;
    return root + octave * 12 + steps[static_cast<size_t>(degree)];
}

MidiTool::Played Scale::onNoteOn(int, int note, int velocity, const sdk::ProcessContext&) {
    return {map(note, choice(kRoot), choice(kScale), choice(kSnap),
                static_cast<int>(std::lround(real(kDegrees)))),
            velocity};
}

// ---------------------------------------------------------------------------------------------

Velocity::Velocity()
    : MidiTool(xmlTypeName, "Velocity",
               {number("In Low", "", 1.0f, 127.0f, 1.0f, 1.0f),
                number("In High", "", 1.0f, 127.0f, 127.0f, 1.0f),
                number("Curve", "", -1.0f, 1.0f, 0.0f),
                number("Out Low", "", 1.0f, 127.0f, 1.0f, 1.0f),
                number("Out High", "", 1.0f, 127.0f, 127.0f, 1.0f),
                number("Random", "", 0.0f, 64.0f, 0.0f, 1.0f), menu("Fixed", {"Off", "On"}, 0)}) {}

int Velocity::shape(int velocity) const {
    const float outLow = real(kOutLow);
    const float outHigh = real(kOutHigh);
    if (choice(kFixed) == 1)
        return static_cast<int>(std::lround(outHigh));
    const float inLow = std::min(real(kInLow), real(kInHigh));
    const float inHigh = std::max(real(kInLow), real(kInHigh));
    float x = inHigh > inLow ? std::clamp((static_cast<float>(velocity) - inLow) / (inHigh - inLow),
                                          0.0f, 1.0f)
                             : 1.0f;
    // Curve above zero lifts soft notes (harder playing), below zero pushes them down.
    x = std::pow(x, std::pow(4.0f, -real(kCurve)));
    return static_cast<int>(std::lround(outLow + (outHigh - outLow) * x));
}

MidiTool::Played Velocity::onNoteOn(int, int note, int velocity, const sdk::ProcessContext&) {
    int out = shape(velocity);
    const float spread = real(kRandom);
    if (spread > 0.0f)
        out += static_cast<int>(std::lround((random() * 2.0f - 1.0f) * spread));
    return {note, std::clamp(out, 1, 127)};
}

// ---------------------------------------------------------------------------------------------

NoteLength::NoteLength()
    : MidiTool(xmlTypeName, "Note Length",
               {menu("Sync", {"Off", "On"}, 0),
                [] {
                    auto d = number("Time", "ms", 1.0f, 8000.0f, 250.0f);
                    d.scale = sdk::ParameterScale::Logarithmic;
                    d.scaleAnchor = 250.0f;
                    return d;
                }(),
                menu("Division",
                     {"1/32", "1/16", "1/16D", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/2D", "1 Bar",
                      "2 Bars", "4 Bars"},
                     3),
                number("Gate", "%", 1.0f, 200.0f, 100.0f),
                menu("Trigger", {"Press", "Release"}, 0)}) {}

bool NoteLength::playsOnRelease() const {
    return choice(kTrigger) == 1;
}

MidiTool::Played NoteLength::onNoteOn(int, int note, int velocity,
                                      const sdk::ProcessContext& context) {
    const double seconds =
        choice(kSync) == 1
            ? 60.0 / bpmOf(context) *
                  kDivisionBeats[static_cast<size_t>(std::clamp(choice(kDivision), 0, 11))]
            : real(kTime) * 0.001;
    const double length = seconds * real(kGate) * 0.01 * sampleRate();
    return {note, velocity, std::max<std::int64_t>(1, static_cast<std::int64_t>(length))};
}

// ---------------------------------------------------------------------------------------------

Random::Random()
    : MidiTool(xmlTypeName, "Random",
               {percent("Chance", 0.5f), number("Choices", "", 1.0f, 24.0f, 1.0f, 1.0f),
                number("Step", "st", 1.0f, 12.0f, 12.0f, 1.0f),
                menu("Direction", {"Up", "Down", "Both"}, 2), percent("Skip", 0.0f)}) {}

MidiTool::Played Random::onNoteOn(int, int note, int velocity, const sdk::ProcessContext&) {
    if (random() < real(kSkip))
        return {};
    if (random() >= real(kChance))
        return {note, velocity};
    const int choices = static_cast<int>(std::lround(real(kChoices)));
    const int step = static_cast<int>(std::lround(real(kStep)));
    const int amount = 1 + std::min(choices - 1, static_cast<int>(random() * choices));
    int sign = 1;
    switch (choice(kDirection)) {
        case 1:
            sign = -1;
            break;
        case 2:
            sign = random() < 0.5f ? -1 : 1;
            break;
        default:
            break;
    }
    int moved = note + sign * amount * step;
    // Off the keyboard, the other way instead.
    if (moved < 0 || moved > 127)
        moved = note - sign * amount * step;
    return {moved, velocity};
}

}  // namespace magda::devices::midi
