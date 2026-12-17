// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/Resonators.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace magda::devices::faust {

namespace {

constexpr float kLowestHz = 20.0f;

float flush(float x) {
    return std::abs(x) < 1.0e-15f ? 0.0f : x;
}

}  // namespace

const std::array<std::array<int, Resonators::kVoices>, 10>& Resonators::chords() {
    static const std::array<std::array<int, kVoices>, 10> kChords{{
        {0, 0, 0, 0, 0},     // Unison
        {0, 12, 24, 0, 12},  // Octaves
        {0, 7, 12, 19, 24},  // Fifths
        {0, 4, 7, 12, 16},   // Major
        {0, 3, 7, 12, 15},   // Minor
        {0, 5, 7, 12, 17},   // Sus4
        {0, 4, 7, 11, 14},   // Major 9
        {0, 3, 7, 10, 14},   // Minor 9
        {0, 4, 7, 10, 12},   // Dominant 7
        {0, 2, 4, 7, 9},     // Pentatonic
    }};
    return kChords;
}

Resonators::Resonators() {
    initEffect();
}

std::vector<SlotInfo> Resonators::slotInfos() const {
    std::vector<SlotInfo> infos(kHostSlotCount);
    const auto linear = [](std::string name, std::string unit, float lo, float hi, float def) {
        return SlotInfo{.name = std::move(name),
                        .unit = std::move(unit),
                        .scale = sdk::ParameterScale::Linear,
                        .minValue = lo,
                        .maxValue = hi,
                        .defaultValue = def};
    };
    infos[kNoteSlot] = linear("Note", "", 24.0f, 96.0f, 48.0f);
    infos[kFineSlot] = linear("Fine", "ct", -50.0f, 50.0f, 0.0f);
    infos[kChordSlot].name = "Chord";
    infos[kChordSlot].scale = sdk::ParameterScale::Discrete;
    infos[kChordSlot].choices = {"Unison", "Octaves", "Fifths",  "Major",      "Minor",
                                 "Sus4",   "Major 9", "Minor 9", "Dominant 7", "Pentatonic"};
    infos[kChordSlot].minValue = 0.0f;
    infos[kChordSlot].maxValue = 9.0f;
    infos[kChordSlot].defaultValue = 3.0f;
    infos[kDecaySlot] = SlotInfo{.name = "Decay",
                                 .unit = "s",
                                 .scale = sdk::ParameterScale::Logarithmic,
                                 .minValue = 0.1f,
                                 .maxValue = 10.0f,
                                 .defaultValue = 2.0f,
                                 .scaleAnchor = 1.5f};
    infos[kBrightSlot] = linear("Bright", "", 0.0f, 1.0f, 0.6f);
    infos[kSpreadSlot] = linear("Spread", "", 0.0f, 1.0f, 0.5f);
    infos[kMixSlot] = linear("Mix", "", 0.0f, 1.0f, 0.5f);
    infos[kOutputSlot] = linear("Output", "dB", -24.0f, 12.0f, 0.0f);
    return infos;
}

int Resonators::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

float Resonators::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

void Resonators::onPrepare(double sampleRate, int) {
    const auto size =
        std::bit_ceil(static_cast<unsigned>(std::max(1.0, sampleRate) / kLowestHz) + 8u);
    for (auto& voice : voices_)
        voice.line.assign(size, 0.0f);
    mask_ = static_cast<int>(size) - 1;
    onReset();
}

void Resonators::onReset() {
    for (auto& voice : voices_) {
        std::fill(voice.line.begin(), voice.line.end(), 0.0f);
        voice.write = 0;
        voice.lowpass = 0.0f;
    }
    primed_ = false;
}

void Resonators::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), 2);
    if (channels <= 0 || voices_[0].line.empty())
        return;
    const auto rate = static_cast<float>(std::max(1.0, currentSampleRate()));

    const float root = std::round(real(kNoteSlot)) + real(kFineSlot) * 0.01f;
    const auto& chord = chords()[static_cast<size_t>(choice(kChordSlot))];
    const float decay = real(kDecaySlot);
    // Bright: the loop's one-pole low-pass, from dark (0) to open (1).
    const float damp = 0.05f + 0.95f * real(kBrightSlot);
    const float spread = real(kSpreadSlot);
    const float mixTarget = real(kMixSlot);
    const float outputTarget = std::pow(10.0f, real(kOutputSlot) / 20.0f);
    const float glide = 1.0f - std::exp(-1.0f / (0.02f * rate));
    const float maxDelay = static_cast<float>(mask_ - 4);

    std::array<float, kVoices> target{}, feedback{}, panL{}, panR{};
    for (int v = 0; v < kVoices; ++v) {
        // Unison spreads its five strings a few cents apart, so they beat a little.
        const float detune = chord[0] == chord[4] ? (static_cast<float>(v) - 2.0f) * 0.06f : 0.0f;
        const float hz =
            440.0f * std::exp2((root + static_cast<float>(chord[v]) + detune - 69.0f) / 12.0f);
        target[v] = std::clamp(rate / hz, 2.0f, maxDelay);
        feedback[v] = std::pow(10.0f, -3.0f * target[v] / (decay * rate));
        // Strings alternate sides, as far apart as Spread says.
        const float side = (v % 2 == 0 ? -1.0f : 1.0f) * spread * (v == 0 ? 0.0f : 1.0f);
        const float angle = (side + 1.0f) * 0.25f * 3.14159265f;
        panL[v] = std::cos(angle) * 1.41421356f;
        panR[v] = std::sin(angle) * 1.41421356f;
    }
    if (!primed_) {
        for (int v = 0; v < kVoices; ++v)
            voices_[v].delay = target[v];
        mixGain_ = mixTarget;
        outputGain_ = outputTarget;
        primed_ = true;
    }

    float* left = context.audio.channel(0);
    float* right = channels > 1 ? context.audio.channel(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
        mixGain_ += glide * (mixTarget - mixGain_);
        outputGain_ += glide * (outputTarget - outputGain_);
        const float dryL = left[i];
        const float dryR = right != nullptr ? right[i] : dryL;
        const float in = 0.5f * (dryL + dryR);
        float wetL = 0.0f, wetR = 0.0f;
        for (int v = 0; v < kVoices; ++v) {
            auto& voice = voices_[static_cast<size_t>(v)];
            voice.delay += glide * (target[v] - voice.delay);
            const float position = static_cast<float>(voice.write) - voice.delay;
            const float base = std::floor(position);
            const float t = position - base;
            const int a = static_cast<int>(base) & mask_;
            const int b = (a + 1) & mask_;
            const float delayed =
                voice.line[static_cast<size_t>(a)] +
                t * (voice.line[static_cast<size_t>(b)] - voice.line[static_cast<size_t>(a)]);
            voice.lowpass = flush(voice.lowpass + damp * (delayed - voice.lowpass));
            const float y = std::clamp(in * 0.25f + feedback[v] * voice.lowpass, -4.0f, 4.0f);
            voice.line[static_cast<size_t>(voice.write)] = y;
            voice.write = (voice.write + 1) & mask_;
            wetL += y * panL[v];
            wetR += y * panR[v];
        }
        wetL *= 0.4f;
        wetR *= 0.4f;
        const float outL = (dryL + mixGain_ * (wetL - dryL)) * outputGain_;
        const float outR = (dryR + mixGain_ * (wetR - dryR)) * outputGain_;
        left[i] = std::isfinite(outL) ? outL : 0.0f;
        if (right != nullptr)
            right[i] = std::isfinite(outR) ? outR : 0.0f;
    }
}

}  // namespace magda::devices::faust
