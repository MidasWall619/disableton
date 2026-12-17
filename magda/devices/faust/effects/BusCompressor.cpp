// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/BusCompressor.hpp"

#include <algorithm>
#include <cmath>

namespace magda::devices::faust {

namespace {

constexpr float kPi = 3.14159265358979f;

float timeCoef(float ms, double sampleRate) {
    return 1.0f -
           std::exp(-1.0f / (std::max(ms, 0.001f) * 0.001f * static_cast<float>(sampleRate)));
}

float dbToGain(float db) {
    return std::pow(10.0f, db / 20.0f);
}

}  // namespace

// ---- BusCompressorCore -------------------------------------------------------------------

void BusCompressorCore::prepare(double sampleRate, int) {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    reset();
}

void BusCompressorCore::reset() {
    reduction_ = 0.0f;
    slowReduction_ = 0.0f;
    hpS1_.fill(0.0f);
    hpS2_.fill(0.0f);
}

float BusCompressorCore::reductionDb(float levelDb, float thresholdDb, float ratio) {
    const float over = levelDb - thresholdDb;
    const float slope = 1.0f - 1.0f / std::max(ratio, 1.0f);
    if (over <= -kKneeDb * 0.5f)
        return 0.0f;
    if (over >= kKneeDb * 0.5f)
        return over * slope;
    const float into = over + kKneeDb * 0.5f;
    return slope * into * into / (2.0f * kKneeDb);
}

float BusCompressorCore::softClip(float sample) {
    // Untouched up to 0.75, then a smooth bend that meets full scale flat.
    constexpr float kKnee = 0.75f;
    const float magnitude = std::abs(sample);
    if (magnitude <= kKnee)
        return sample;
    const float span = 1.0f - kKnee;
    const float bent = kKnee + span * std::tanh((magnitude - kKnee) / span);
    return std::copysign(bent, sample);
}

float BusCompressorCore::process(magda::BufferView audio, const magda::ConstBufferView* key,
                                 int numSamples, const Settings& s) {
    const int channels = std::min(audio.numChannels(), 2);
    const bool external = key != nullptr && key->numChannels() > 0;
    const int keyChannels = external ? std::min(key->numChannels(), 2) : channels;

    const float g =
        std::tan(kPi * std::min(s.keyHighPassHz, static_cast<float>(sampleRate_) * 0.45f) /
                 static_cast<float>(sampleRate_));
    const float k = std::sqrt(2.0f);  // Butterworth
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const bool filterKey = s.keyHighPassHz > 21.0f;

    const bool autoRelease = s.releaseMs <= 0.0f;
    const float attack = timeCoef(s.attackMs, sampleRate_);
    const float release = timeCoef(autoRelease ? 60.0f : s.releaseMs, sampleRate_);
    // Auto: the slow follower only builds under pressure that lasts, and lets go slowly.
    const float slowAttack = timeCoef(400.0f, sampleRate_);
    const float slowRelease = timeCoef(1500.0f, sampleRate_);
    const float makeup = dbToGain(s.makeupDb);
    const float mix = std::clamp(s.mix, 0.0f, 1.0f);

    float deepest = 0.0f;
    for (int i = 0; i < numSamples; ++i) {
        float peak = 0.0f;
        for (int c = 0; c < keyChannels; ++c) {
            float x = external ? key->channel(c)[i] : audio.channel(c)[i];
            if (filterKey) {
                auto& s1 = hpS1_[static_cast<size_t>(c)];
                auto& s2 = hpS2_[static_cast<size_t>(c)];
                const float hp = (x - (g + k) * s1 - s2) * a1;
                const float bp = g * hp + s1;
                const float lp = g * bp + s2;
                s1 = g * hp + bp;
                s2 = g * bp + lp;
                x = hp;
            }
            peak = std::max(peak, std::abs(x));
        }
        const float levelDb = 20.0f * std::log10(std::max(peak, 1.0e-6f));
        const float target =
            std::min(reductionDb(levelDb, s.thresholdDb, s.ratio), std::max(s.rangeDb, 0.0f));

        reduction_ += (target > reduction_ ? attack : release) * (target - reduction_);
        float applied = reduction_;
        if (autoRelease) {
            slowReduction_ +=
                (target > slowReduction_ ? slowAttack : slowRelease) * (target - slowReduction_);
            applied = std::max(reduction_, slowReduction_);
        }
        if (!std::isfinite(applied)) {
            reset();
            applied = 0.0f;
        }
        deepest = std::max(deepest, applied);

        const float gain = dbToGain(-applied) * makeup;
        for (int c = 0; c < audio.numChannels(); ++c) {
            float* samples = audio.channel(c);
            const float dry = samples[i];
            float wet = dry * (c < 2 ? gain : 1.0f);
            if (s.softClip)
                wet = softClip(wet);
            samples[i] = dry + (wet - dry) * mix;
        }
    }
    return deepest;
}

// ---- BusCompressor ------------------------------------------------------------------------

BusCompressor::BusCompressor() {
    initEffect();
}

std::vector<SlotInfo> BusCompressor::slotInfos() const {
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
    infos[kThresholdSlot] = {.name = "Threshold",
                             .unit = "dB",
                             .scale = sdk::ParameterScale::Linear,
                             .minValue = -40.0f,
                             .maxValue = 0.0f,
                             .defaultValue = -10.0f};
    infos[kRatioSlot] = discrete("Ratio", {"1.5:1", "2:1", "4:1", "10:1"}, 1);
    infos[kAttackSlot] =
        discrete("Attack", {"0.03 ms", "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms"}, 4);
    infos[kReleaseSlot] =
        discrete("Release", {"0.1 s", "0.2 s", "0.4 s", "0.6 s", "0.8 s", "1.2 s", "Auto"}, 6);
    infos[kMakeupSlot] = {.name = "Makeup",
                          .unit = "dB",
                          .scale = sdk::ParameterScale::Linear,
                          .minValue = 0.0f,
                          .maxValue = 24.0f,
                          .defaultValue = 0.0f};
    infos[kRangeSlot] = {.name = "Range",
                         .unit = "dB",
                         .scale = sdk::ParameterScale::Linear,
                         .minValue = 1.0f,
                         .maxValue = 60.0f,
                         .defaultValue = 60.0f};
    infos[kMixSlot] = {.name = "Mix",
                       .scale = sdk::ParameterScale::Linear,
                       .minValue = 0.0f,
                       .maxValue = 1.0f,
                       .defaultValue = 1.0f};
    infos[kKeyHighPassSlot] = {.name = "SC HPF",
                               .unit = "Hz",
                               .scale = sdk::ParameterScale::Logarithmic,
                               .minValue = 20.0f,
                               .maxValue = 500.0f,
                               .defaultValue = 20.0f,
                               .scaleAnchor = 100.0f};
    infos[kSoftClipSlot] = discrete("Soft Clip", {"Off", "On"}, 0);
    return infos;
}

int BusCompressor::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

void BusCompressor::onPrepare(double sampleRate, int maximumBlockSize) {
    core_.prepare(sampleRate, maximumBlockSize);
}

void BusCompressor::onReset() {
    core_.reset();
}

void BusCompressor::processAudio(sdk::ProcessContext& context) {
    const auto real = [this](int slot) {
        return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
    };
    const BusCompressorCore::Settings settings{
        .thresholdDb = real(kThresholdSlot),
        .ratio = kRatios[static_cast<size_t>(choice(kRatioSlot))],
        .attackMs = kAttacksMs[static_cast<size_t>(choice(kAttackSlot))],
        .releaseMs = kReleasesMs[static_cast<size_t>(choice(kReleaseSlot))],
        .makeupDb = real(kMakeupSlot),
        .rangeDb = real(kRangeSlot),
        .mix = real(kMixSlot),
        .keyHighPassHz = real(kKeyHighPassSlot),
        .softClip = choice(kSoftClipSlot) == 1,
    };
    const magda::ConstBufferView* key = context.sidechain ? &*context.sidechain : nullptr;
    gainReductionDb_.store(core_.process(context.audio, key, context.numSamples(), settings),
                           std::memory_order_relaxed);
}

}  // namespace magda::devices::faust
