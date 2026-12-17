// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/AutoPan.hpp"

#include <algorithm>
#include <cmath>

#include "devices/faust/effects/Filter.hpp"

namespace magda::devices::faust {

AutoPan::AutoPan() {
    initEffect();
}

std::vector<SlotInfo> AutoPan::slotInfos() const {
    std::vector<SlotInfo> infos(kHostSlotCount);
    const auto discrete = [](std::string name, std::vector<std::string> choices, int def) {
        SlotInfo info;
        info.name = std::move(name);
        info.scale = sdk::ParameterScale::Discrete;
        info.choices = std::move(choices);
        info.minValue = 0.0f;
        info.maxValue = static_cast<float>(info.choices.size() - 1);
        info.defaultValue = static_cast<float>(def);
        return info;
    };
    const auto linear = [](std::string name, std::string unit, float lo, float hi, float def) {
        return SlotInfo{.name = std::move(name),
                        .unit = std::move(unit),
                        .scale = sdk::ParameterScale::Linear,
                        .minValue = lo,
                        .maxValue = hi,
                        .defaultValue = def};
    };
    infos[kModeSlot] = discrete("Mode", {"Pan", "Tremolo"}, 0);
    infos[kAmountSlot] = linear("Amount", "", 0.0f, 1.0f, 0.5f);
    infos[kSyncSlot] = discrete("Sync", {"Hz", "Sync"}, 1);
    infos[kRateSlot] = SlotInfo{.name = "Rate",
                                .unit = "Hz",
                                .scale = sdk::ParameterScale::Logarithmic,
                                .minValue = 0.01f,
                                .maxValue = 40.0f,
                                .defaultValue = 2.0f,
                                .scaleAnchor = 1.0f};
    infos[kDivisionSlot] =
        discrete("Division",
                 {"1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D",
                  "1/2", "1 Bar", "2 Bars", "4 Bars", "8 Bars"},
                 8);
    infos[kShapeSlot] =
        discrete("Shape", {"Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random"}, 0);
    infos[kPhaseSlot] = linear("Phase", "deg", 0.0f, 360.0f, 180.0f);
    infos[kOffsetSlot] = linear("Offset", "deg", 0.0f, 360.0f, 0.0f);
    infos[kSmoothSlot] = linear("Smooth", "", 0.0f, 1.0f, 0.2f);
    infos[kOutputSlot] = linear("Output", "dB", -24.0f, 12.0f, 0.0f);
    return infos;
}

int AutoPan::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

float AutoPan::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

float AutoPan::sideGain(Mode mode, float amount, float lfo) {
    const float up = std::clamp(0.5f + 0.5f * lfo, 0.0f, 1.0f);
    // Pan: a quarter sine keeps the two sides' power constant as they trade places.
    const float shaped = mode == Mode::Pan ? std::sin(up * 1.57079633f) : up;
    return 1.0f - amount + amount * shaped;
}

void AutoPan::onPrepare(double, int) {
    onReset();
}

void AutoPan::onReset() {
    phase_ = 0.0;
    held_ = 0.0f;
    gain_ = {1.0f, 1.0f};
    primed_ = false;
}

void AutoPan::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), 2);
    if (channels <= 0)
        return;
    const double sampleRate = std::max(1.0, currentSampleRate());

    const auto mode = static_cast<Mode>(choice(kModeSlot));
    const auto shape = static_cast<Filter::LfoShape>(choice(kShapeSlot));
    const float amount = real(kAmountSlot);
    const bool synced = choice(kSyncSlot) == 1;
    const double divisionBeats = Filter::kDivisionBeats[choice(kDivisionSlot)];
    const double rateHz =
        synced ? std::max(1.0f, currentBpm()) / 60.0 / divisionBeats : real(kRateSlot);
    const bool followsSong = synced && context.isPlaying && context.tempoMap != nullptr;
    // Tremolo moves both sides together; one channel always does.
    const double spread = mode == Mode::Tremolo || channels < 2 ? 0.0 : real(kPhaseSlot) / 360.0;
    const double offset = real(kOffsetSlot) / 360.0;
    const float smoothSeconds = 0.0005f + real(kSmoothSlot) * 0.03f;
    const float coef = 1.0f - std::exp(-1.0f / (smoothSeconds * static_cast<float>(sampleRate)));
    const float outputTarget = std::pow(10.0f, real(kOutputSlot) / 20.0f);

    // The LFO steps once per 16 samples, the gains glide every sample.
    constexpr int kChunk = 16;
    for (int start = 0; start < numSamples; start += kChunk) {
        const int count = std::min(kChunk, numSamples - start);
        const double previous = phase_;
        if (followsSong) {
            const double beats =
                context.tempoMap->beatsAtSeconds(context.timelineStartSeconds + start / sampleRate);
            phase_ = beats / divisionBeats - std::floor(beats / divisionBeats);
        } else {
            phase_ += rateHz * count / sampleRate;
            phase_ -= std::floor(phase_);
        }
        if (phase_ < previous) {
            random_ ^= random_ << 13;
            random_ ^= random_ >> 17;
            random_ ^= random_ << 5;
            held_ =
                static_cast<float>(random_ & 0xffffff) / static_cast<float>(0xffffff) * 2.0f - 1.0f;
        }
        std::array<float, 2> target{};
        for (int c = 0; c < channels; ++c) {
            // The right side runs Phase behind the left: half a cycle swaps the sides.
            const double p = phase_ + offset + (c == 1 ? spread : 0.0);
            const float lfo = Filter::lfoValue(shape, p, c == 1 && spread > 0.0 ? -held_ : held_);
            target[static_cast<size_t>(c)] = sideGain(mode, amount, lfo);
        }
        if (!primed_) {
            gain_ = target;
            outputGain_ = outputTarget;
            primed_ = true;
        }
        for (int c = 0; c < channels; ++c) {
            float* samples = context.audio.channel(c) + start;
            float g = gain_[static_cast<size_t>(c)];
            float out = outputGain_;
            for (int i = 0; i < count; ++i) {
                g += coef * (target[static_cast<size_t>(c)] - g);
                out += 0.002f * (outputTarget - out);
                samples[i] *= g * out;
            }
            gain_[static_cast<size_t>(c)] = g;
            if (c == channels - 1)
                outputGain_ = out;
        }
    }
}

}  // namespace magda::devices::faust
