// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Wavetable synth, JUCE-free.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "devices/synth/Wavetable.hpp"

namespace {

using magda::devices::synth::Wavetable;
using magda::devices::synth::WavetableBank;
using magda::sdk::MidiEvent;

struct Input final : magda::sdk::MidiInput {
    std::vector<MidiEvent> events;
    int size() const override {
        return static_cast<int>(events.size());
    }
    const MidiEvent& event(int index) const override {
        return events[static_cast<size_t>(index)];
    }
    bool isAllNotesOff() const override {
        return false;
    }
};

struct Rig {
    Wavetable synth;
    std::vector<float> left, right;

    Rig() {
        synth.prepare({.sampleRate = 48000.0, .maximumBlockSize = 512});
    }

    void set(int slot, float real) {
        synth.setParameterValue(slot,
                                magda::sdk::realToNormalized(
                                    real, magda::sdk::domainOf(synth.parameterDescriptor(slot))));
    }

    /// Runs @p samples in blocks of 512, @p events at the start; appends to left and right.
    void run(int samples, std::vector<MidiEvent> events = {}) {
        std::vector<float> l(512), r(512);
        float* channels[2] = {l.data(), r.data()};
        for (int done = 0; done < samples; done += 512) {
            Input in;
            if (done == 0)
                in.events = events;
            magda::sdk::ProcessContext context;
            context.audio = magda::BufferView(channels, 2, 512);
            context.midiIn = &in;
            synth.process(context);
            left.insert(left.end(), l.begin(), l.end());
            right.insert(right.end(), r.begin(), r.end());
        }
    }
};

double rms(const std::vector<float>& x, size_t from, size_t to) {
    double sum = 0.0;
    for (size_t i = from; i < to; ++i)
        sum += double(x[i]) * x[i];
    return std::sqrt(sum / double(to - from));
}

/// The lag in [lo, hi] where @p x best matches itself.
int bestLag(const std::vector<float>& x, size_t from, int lo, int hi) {
    int best = lo;
    double bestScore = -1e30;
    for (int lag = lo; lag <= hi; ++lag) {
        double score = 0.0;
        for (size_t i = from; i < from + 4096; ++i)
            score += double(x[i]) * x[i + size_t(lag)];
        if (score > bestScore) {
            bestScore = score;
            best = lag;
        }
    }
    return best;
}

}  // namespace

TEST_CASE("Wavetable: the Basic table starts as a sine", "[wavetable]") {
    const auto& bank = WavetableBank::instance();
    REQUIRE(bank.read(0, 0.0f, 0, 0.25) == Catch::Approx(1.0).margin(0.01));
    REQUIRE(bank.read(0, 0.0f, 0, 0.75) == Catch::Approx(-1.0).margin(0.01));
    REQUIRE(bank.read(0, 0.0f, 5, 0.0) == Catch::Approx(0.0).margin(0.01));
}

TEST_CASE("Wavetable: a note's top harmonic stays under Nyquist", "[wavetable]") {
    for (double hz : {30.0, 220.0, 1000.0, 4186.0}) {
        const double maxHarmonic = 21600.0 / hz;
        const int level = WavetableBank::levelFor(maxHarmonic);
        REQUIRE((1024 >> level) * hz <= 21600.0 + 1e-6);
        // And no more than one octave of harmonics is thrown away.
        REQUIRE((1024 >> level) * 2 * hz > 21600.0 / 2.0);
    }
}

TEST_CASE("Wavetable: plays the note at its pitch, then releases", "[wavetable]") {
    Rig rig;
    rig.set(Wavetable::kOsc1Position, 0.0f);  // sine
    rig.set(Wavetable::kCutoff, 20000.0f);
    rig.set(Wavetable::kAmpRelease, 50.0f);
    rig.run(8192, {MidiEvent::noteOn(1, 69, 127, 0)});
    REQUIRE(rig.synth.activeVoices() == 1);
    REQUIRE(rms(rig.left, 2048, 8192) > 0.05);
    // 440 Hz at 48 kHz repeats every 109.09 samples.
    REQUIRE(std::abs(bestLag(rig.left, 2048, 90, 130) - 109) <= 1);
    rig.run(24576, {MidiEvent::noteOff(1, 69, 0, 0)});
    REQUIRE(rig.synth.activeVoices() == 0);
    REQUIRE(rms(rig.left, rig.left.size() - 2048, rig.left.size()) < 1e-4);
}

TEST_CASE("Wavetable: unison spreads the sound across the stereo field", "[wavetable]") {
    Rig mono, wide;
    wide.set(Wavetable::kUnison, 3.0f);  // four copies
    wide.set(Wavetable::kUnisonSpread, 100.0f);
    mono.run(4096, {MidiEvent::noteOn(1, 57, 100, 0)});
    wide.run(4096, {MidiEvent::noteOn(1, 57, 100, 0)});
    double monoDiff = 0.0, wideDiff = 0.0;
    for (size_t i = 1024; i < 4096; ++i) {
        monoDiff += std::abs(mono.left[i] - mono.right[i]);
        wideDiff += std::abs(wide.left[i] - wide.right[i]);
    }
    REQUIRE(monoDiff < 1e-3);
    REQUIRE(wideDiff > 1.0);
}

TEST_CASE("Wavetable: no more than sixteen voices, every table finite", "[wavetable]") {
    Rig rig;
    std::vector<MidiEvent> chord;
    for (int n = 0; n < 24; ++n)
        chord.push_back(MidiEvent::noteOn(1, 36 + 3 * n, 100, 0));
    for (int t = 0; t < WavetableBank::instance().tableCount(); ++t) {
        rig.set(Wavetable::kOsc1Table, float(t));
        rig.set(Wavetable::kOsc1Position, 100.0f);
        rig.run(2048, t == 0 ? chord : std::vector<MidiEvent>{});
    }
    REQUIRE(rig.synth.activeVoices() == Wavetable::kVoices);
    float peak = 0.0f;
    for (float s : rig.left) {
        REQUIRE(std::isfinite(s));
        peak = std::max(peak, std::abs(s));
    }
    REQUIRE(peak < 10.0f);  // a full chord of saws, unclipped
}

TEST_CASE("Wavetable: the mod envelope sweeps the filter", "[wavetable]") {
    Rig plain, swept;
    for (Rig* r : {&plain, &swept}) {
        r->set(Wavetable::kOsc1Table, 0.0f);
        r->set(Wavetable::kOsc1Position, 66.0f);  // saw
        r->set(Wavetable::kCutoff, 200.0f);
        r->set(Wavetable::kKeyTrack, 0.0f);
    }
    swept.set(Wavetable::kModSustain, 100.0f);
    swept.set(Wavetable::kEnvCutoff, 5.0f);
    plain.run(8192, {MidiEvent::noteOn(1, 48, 127, 0)});
    swept.run(8192, {MidiEvent::noteOn(1, 48, 127, 0)});
    REQUIRE(rms(swept.left, 4096, 8192) > 1.5 * rms(plain.left, 4096, 8192));
}
