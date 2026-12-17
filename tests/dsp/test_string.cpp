// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the String instrument, JUCE-free.

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "devices/synth/String.hpp"

namespace {

using magda::devices::synth::String;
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
    String synth;
    std::vector<float> left, right;

    Rig() {
        synth.prepare({.sampleRate = 48000.0, .maximumBlockSize = 512});
    }

    void set(int slot, float real) {
        synth.setParameterValue(slot,
                                magda::sdk::realToNormalized(
                                    real, magda::sdk::domainOf(synth.parameterDescriptor(slot))));
    }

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

/// The lag in [lo, hi] where @p x best matches itself, refined between samples.
double bestLag(const std::vector<float>& x, size_t from, int lo, int hi) {
    std::vector<double> score(static_cast<size_t>(hi + 2), 0.0);
    int best = lo;
    for (int lag = lo - 1; lag <= hi + 1; ++lag) {
        double s = 0.0;
        for (size_t i = from; i < from + 8192; ++i)
            s += double(x[i]) * x[i + size_t(lag)];
        score[size_t(lag)] = s;
    }
    for (int lag = lo; lag <= hi; ++lag)
        if (score[size_t(lag)] > score[size_t(best)])
            best = lag;
    const double a = score[size_t(best - 1)], b = score[size_t(best)], c = score[size_t(best + 1)];
    return best + 0.5 * (a - c) / (a - 2.0 * b + c);
}

}  // namespace

TEST_CASE("String: a plucked note rings at its pitch and fades", "[string]") {
    Rig rig;
    rig.set(String::kBody, 0.0f);
    rig.run(48000, {MidiEvent::noteOn(1, 57, 110, 0)});
    REQUIRE(rig.synth.activeVoices() == 1);
    // 220 Hz at 48 kHz repeats every 218.18 samples.
    REQUIRE(std::abs(bestLag(rig.left, 4096, 200, 240) - 218.18) < 0.6);
    REQUIRE(rms(rig.left, 0, 4800) > 0.02);
    REQUIRE(rms(rig.left, 43200, 48000) < rms(rig.left, 0, 4800));
}

TEST_CASE("String: stiffness keeps the note in tune", "[string]") {
    Rig rig;
    rig.set(String::kBody, 0.0f);
    rig.set(String::kStiffness, 80.0f);
    rig.set(String::kDamping, 70.0f);
    rig.run(24576, {MidiEvent::noteOn(1, 45, 110, 0)});
    // 110 Hz: 436.36 samples.
    REQUIRE(std::abs(bestLag(rig.left, 4096, 400, 470) - 436.36) < 2.0);
}

TEST_CASE("String: the bow sustains while held, then stops", "[string]") {
    Rig rig;
    rig.set(String::kExciter, float(String::kBow));
    rig.set(String::kDecay, 10.0f);
    rig.run(96000, {MidiEvent::noteOn(1, 50, 100, 0)});
    const double early = rms(rig.left, 24000, 48000);
    const double late = rms(rig.left, 72000, 96000);
    REQUIRE(early > 0.01);
    REQUIRE(late > 0.5 * early);
    rig.run(48000, {MidiEvent::noteOff(1, 50, 0, 0)});
    REQUIRE(rig.synth.activeVoices() == 0);
}

TEST_CASE("String: every exciter and body stays finite and bounded", "[string]") {
    for (int exciter = 0; exciter < 5; ++exciter)
        for (int body = 0; body < 6; ++body) {
            Rig rig;
            rig.set(String::kExciter, float(exciter));
            rig.set(String::kBody, float(body));
            rig.set(String::kBodyMix, 100.0f);
            rig.set(String::kForce, 100.0f);
            std::vector<MidiEvent> chord;
            for (int n : {28, 40, 52, 64, 76, 88, 100})
                chord.push_back(MidiEvent::noteOn(1, n, 127, 0));
            rig.run(24576, chord);
            float peak = 0.0f;
            for (float s : rig.left) {
                REQUIRE(std::isfinite(s));
                peak = std::max(peak, std::abs(s));
            }
            INFO("exciter " << exciter << " body " << body);
            REQUIRE(peak > 0.005f);
            REQUIRE(peak < 4.0f);
        }
}

TEST_CASE("String: letting go damps the string", "[string]") {
    Rig rig;
    rig.set(String::kDecay, 20.0f);
    rig.set(String::kRelease, 50.0f);
    rig.run(4096, {MidiEvent::noteOn(1, 60, 100, 0)});
    rig.run(24576, {MidiEvent::noteOff(1, 60, 0, 0)});
    REQUIRE(rig.synth.activeVoices() == 0);
}
