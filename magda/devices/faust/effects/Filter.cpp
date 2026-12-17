// SPDX-FileCopyrightText: Conceptual Machines
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/Filter.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "devices/faust/effects/FilterEngines.hpp"

namespace magda::devices::faust {

Filter::Filter() {
    initEffect();
}

::dsp* Filter::createEngineDsp(int engineIndex) const {
    return createFilterDsp(engineIndex);
}

int Filter::activeEngine() const {
    const auto family = static_cast<FilterFamily>(selectedEngine());
    // As writeZones() reads a menu slot: its position over the engine's own mode count.
    const auto step = [this](int slot, int count) {
        return static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1)));
    };
    return filterDspFor(family, step(kModeSlot, filterModeCount(family)), step(kPolesSlot, 3));
}

std::vector<SlotInfo> Filter::slotInfos() const {
    std::vector<SlotInfo> infos(kHostSlotCount);
    infos[kCutoffSlot] = {.name = "Cutoff",
                          .unit = "Hz",
                          .scale = sdk::ParameterScale::Logarithmic,
                          .minValue = 20.0f,
                          .maxValue = 20000.0f,
                          .defaultValue = 1000.0f,
                          .scaleAnchor = 1000.0f};
    infos[kResonanceSlot] = {.name = "Resonance",
                             .scale = sdk::ParameterScale::Linear,
                             .minValue = 0.0f,
                             .maxValue = 1.0f,
                             .defaultValue = 0.0f};
    infos[kDriveSlot] = {.name = "Drive",
                         .scale = sdk::ParameterScale::Linear,
                         .minValue = 0.0f,
                         .maxValue = 1.0f,
                         .defaultValue = 0.0f};
    infos[kEngineSlot].name = "Engine";
    infos[kEngineSlot].scale = sdk::ParameterScale::Discrete;
    infos[kEngineSlot].choices = {"SVF",        "Ladder", "Korg 35", "Oberheim",
                                  "Sallen-Key", "Diode",  "Comb"};
    infos[kEngineSlot].minValue = 0.0f;
    infos[kEngineSlot].maxValue = static_cast<float>(infos[kEngineSlot].choices.size() - 1);
    infos[kEngineSlot].defaultValue = 0.0f;
    // The full set; the active engine narrows it at runtime.
    infos[kModeSlot].name = "Mode";
    infos[kModeSlot].scale = sdk::ParameterScale::Discrete;
    infos[kModeSlot].choices = {"LP", "BP", "HP", "Notch", "Notch+"};
    infos[kModeSlot].minValue = 0.0f;
    infos[kModeSlot].maxValue = static_cast<float>(infos[kModeSlot].choices.size() - 1);
    infos[kModeSlot].defaultValue = 0.0f;
    // Blends a post-filter soft limiter into the active engine.
    infos[kLimitSlot] = {.name = "Limit",
                         .scale = sdk::ParameterScale::Linear,
                         .minValue = 0.0f,
                         .maxValue = 1.0f,
                         .defaultValue = 0.0f};
    infos[kMixSlot] = {.name = "Mix",
                       .scale = sdk::ParameterScale::Linear,
                       .minValue = 0.0f,
                       .maxValue = 1.0f,
                       .defaultValue = 1.0f};
    infos[kPolesSlot].name = "Poles";
    infos[kPolesSlot].scale = sdk::ParameterScale::Discrete;
    // DISABLETON: named by slope; the choice positions, which projects store, are unchanged.
    infos[kPolesSlot].choices = {"12 dB", "24 dB", "36 dB"};
    infos[kPolesSlot].minValue = 0.0f;
    infos[kPolesSlot].maxValue = 2.0f;
    infos[kPolesSlot].defaultValue = 0.0f;

    // DISABLETON: the LFO and envelope follower that move the cutoff.
    infos[kLfoAmountSlot] = {.name = "LFO Amount",
                             .scale = sdk::ParameterScale::Linear,
                             .minValue = -1.0f,
                             .maxValue = 1.0f,
                             .defaultValue = 0.0f};
    infos[kLfoRateSlot] = {.name = "LFO Rate",
                           .unit = "Hz",
                           .scale = sdk::ParameterScale::Logarithmic,
                           .minValue = 0.01f,
                           .maxValue = 40.0f,
                           .defaultValue = 1.0f,
                           .scaleAnchor = 1.0f};
    infos[kLfoSyncSlot].name = "LFO Sync";
    infos[kLfoSyncSlot].scale = sdk::ParameterScale::Discrete;
    infos[kLfoSyncSlot].choices = {"Hz", "Sync"};
    infos[kLfoSyncSlot].minValue = 0.0f;
    infos[kLfoSyncSlot].maxValue = 1.0f;
    infos[kLfoSyncSlot].defaultValue = 0.0f;
    infos[kLfoDivisionSlot].name = "LFO Division";
    infos[kLfoDivisionSlot].scale = sdk::ParameterScale::Discrete;
    infos[kLfoDivisionSlot].choices = {"1/32", "1/16T", "1/16",   "1/16D",  "1/8T",
                                       "1/8",  "1/8D",  "1/4T",   "1/4",    "1/4D",
                                       "1/2",  "1 Bar", "2 Bars", "4 Bars", "8 Bars"};
    infos[kLfoDivisionSlot].minValue = 0.0f;
    infos[kLfoDivisionSlot].maxValue =
        static_cast<float>(infos[kLfoDivisionSlot].choices.size() - 1);
    infos[kLfoDivisionSlot].defaultValue = 8.0f;  // 1/4
    infos[kLfoShapeSlot].name = "LFO Shape";
    infos[kLfoShapeSlot].scale = sdk::ParameterScale::Discrete;
    infos[kLfoShapeSlot].choices = {"Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random"};
    infos[kLfoShapeSlot].minValue = 0.0f;
    infos[kLfoShapeSlot].maxValue = static_cast<float>(infos[kLfoShapeSlot].choices.size() - 1);
    infos[kLfoShapeSlot].defaultValue = 0.0f;
    infos[kEnvAmountSlot] = {.name = "Env Amount",
                             .scale = sdk::ParameterScale::Linear,
                             .minValue = -1.0f,
                             .maxValue = 1.0f,
                             .defaultValue = 0.0f};
    infos[kEnvAttackSlot] = {.name = "Env Attack",
                             .unit = "ms",
                             .scale = sdk::ParameterScale::Logarithmic,
                             .minValue = 0.1f,
                             .maxValue = 500.0f,
                             .defaultValue = 5.0f,
                             .scaleAnchor = 10.0f};
    infos[kEnvReleaseSlot] = {.name = "Env Release",
                              .unit = "ms",
                              .scale = sdk::ParameterScale::Logarithmic,
                              .minValue = 5.0f,
                              .maxValue = 5000.0f,
                              .defaultValue = 200.0f,
                              .scaleAnchor = 200.0f};
    infos[kEnvSourceSlot].name = "Env Source";
    infos[kEnvSourceSlot].scale = sdk::ParameterScale::Discrete;
    infos[kEnvSourceSlot].choices = {"Input", "Sidechain"};
    infos[kEnvSourceSlot].minValue = 0.0f;
    infos[kEnvSourceSlot].maxValue = 1.0f;
    infos[kEnvSourceSlot].defaultValue = 0.0f;

    return infos;
}

int Filter::slotForDspIdx(int idx) const {
    // The dsps number Cutoff / Resonance / Drive / Mode 0..3 and Poles 5; Engine sits between
    // Drive and Mode on the panel, and neither it nor Limit has a dsp zone. Smoothing (4) stays at
    // its default here.
    switch (idx) {
        case 0:
            return kCutoffSlot;
        case 1:
            return kResonanceSlot;
        case 2:
            return kDriveSlot;
        case 3:
            return kModeSlot;
        case 5:
            return kPolesSlot;
        default:
            return -1;
    }
}

std::vector<std::string> Filter::modeChoicesForEngine(int engineIndex) {
    switch (static_cast<FilterFamily>(engineIndex)) {
        case FilterFamily::SVF:
            return {"LP", "BP", "HP", "Notch", "Notch+"};
        case FilterFamily::Ladder:
            return {"LP"};
        case FilterFamily::Korg35:
            return {"LP", "HP"};
        case FilterFamily::Oberheim:
            return {"LP", "BP", "HP", "Notch"};
        case FilterFamily::SallenKey:
            return {"LP", "BP", "HP"};
        case FilterFamily::Diode:
            return {"LP"};
        case FilterFamily::Comb:
            return {"+", "-"};
    }
    return {"LP"};
}

void Filter::writeExtraZones(int engineIndex) {
    if (engineIndex != static_cast<int>(FilterFamily::SallenKey))
        return;

    if (auto* cutoff = zoneForIdx(engineIndex, 0))
        *cutoff =
            clampSallenKeyCutoffHz(*cutoff, currentSampleRate(), slotInfo(kCutoffSlot).minValue);
}

void Filter::onPrepare(double, int maximumBlockSize) {
    dryFrames_ = std::max(0, maximumBlockSize);
    dry_.assign(static_cast<size_t>(dryFrames_) * kMaxDryChannels, 0.0f);
    onReset();
}

// DISABLETON: the built-in LFO and envelope follower.

void Filter::onReset() {
    lfoPhase_ = 0.0;
    lfoHeld_ = 0.0f;
    envelope_ = 0.0f;
}

float Filter::slotReal(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

bool Filter::modulationActive() const {
    return std::abs(slotReal(kLfoAmountSlot)) > 1.0e-4f ||
           std::abs(slotReal(kEnvAmountSlot)) > 1.0e-4f;
}

float Filter::lfoValue(LfoShape shape, double phase, float held) {
    const float p = static_cast<float>(phase - std::floor(phase));
    switch (shape) {
        case LfoShape::Sine:
            return std::sin(2.0f * 3.14159265358979f * p);
        case LfoShape::Triangle:
            // Starts at the middle and rises, as the sine does.
            return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
        case LfoShape::SawUp:
            return 2.0f * p - 1.0f;
        case LfoShape::SawDown:
            return 1.0f - 2.0f * p;
        case LfoShape::Square:
            return p < 0.5f ? 1.0f : -1.0f;
        case LfoShape::Random:
            return held;
    }
    return 0.0f;
}

void Filter::processAudio(sdk::ProcessContext& context) {
    const int engineIndex = activeEngine();
    float* cutoffZone = zoneForIdx(engineIndex, 0);
    float* smoothingZone = zoneForIdx(engineIndex, 4);
    const int numSamples = context.numSamples();
    const double sampleRate = std::max(1.0, currentSampleRate());

    if (cutoffZone == nullptr || !modulationActive()) {
        if (smoothingZone != nullptr)
            *smoothingZone = 0.02f;  // the dsps' own default
        modulatedCutoffHz_.store(std::numeric_limits<float>::quiet_NaN(),
                                 std::memory_order_relaxed);
        computeEngine(engineIndex, context);
        return;
    }

    // The engines follow a cutoff that moves every chunk without zipper noise, yet fast enough
    // for a 40 Hz wobble.
    if (smoothingZone != nullptr)
        *smoothingZone = 0.002f;

    const float baseHz = *cutoffZone;
    const float lfoAmount = slotReal(kLfoAmountSlot);
    const float envAmount = slotReal(kEnvAmountSlot);
    const auto choice = [this](int slot) {
        const auto& info = slotInfo(slot);
        const int count = static_cast<int>(info.choices.size());
        return std::clamp(
            static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
            count - 1);
    };
    const auto shape = static_cast<LfoShape>(choice(kLfoShapeSlot));
    const bool synced = choice(kLfoSyncSlot) == 1;
    const double divisionBeats = kDivisionBeats[choice(kLfoDivisionSlot)];
    const double bpm = std::max(1.0f, currentBpm());
    const double rateHz = synced ? bpm / 60.0 / divisionBeats : slotReal(kLfoRateSlot);
    const bool followsSong = synced && context.isPlaying && context.tempoMap != nullptr;

    const float attackCoef =
        1.0f -
        std::exp(-1.0f / (slotReal(kEnvAttackSlot) * 0.001f * static_cast<float>(sampleRate)));
    const float releaseCoef =
        1.0f -
        std::exp(-1.0f / (slotReal(kEnvReleaseSlot) * 0.001f * static_cast<float>(sampleRate)));
    const bool keyFromSidechain =
        choice(kEnvSourceSlot) == 1 && context.sidechain && context.sidechain->numChannels() > 0;

    const float ceilingHz = std::min(20000.0f, static_cast<float>(sampleRate * 0.45));
    const bool sallenKey = engineIndex == static_cast<int>(FilterFamily::SallenKey);

    constexpr int kMaxChannels = 32;
    std::array<float*, kMaxChannels> audioPtrs{};
    std::array<const float*, kMaxChannels> keyPtrs{};
    const int channels = std::min(context.audio.numChannels(), kMaxChannels);
    const int keyChannels =
        context.sidechain ? std::min(context.sidechain->numChannels(), kMaxChannels) : 0;
    const int dryChannels = std::min(context.audio.numChannels(), kMaxDryChannels);

    float cutoffHz = baseHz;
    for (int offset = 0; offset < numSamples; offset += kModChunk) {
        const int count = std::min(kModChunk, numSamples - offset);

        // The envelope follower: peak of the key, each sample, then attack and release.
        for (int i = 0; i < count; ++i) {
            float peak = 0.0f;
            if (keyFromSidechain) {
                for (int c = 0; c < keyChannels; ++c)
                    peak = std::max(peak, std::abs(context.sidechain->channel(c)[offset + i]));
            } else if (offset + i < dryFrames_) {
                for (int c = 0; c < dryChannels; ++c)
                    peak = std::max(
                        peak, std::abs(dry_[static_cast<size_t>(c * dryFrames_ + offset + i)]));
            }
            envelope_ += (peak > envelope_ ? attackCoef : releaseCoef) * (peak - envelope_);
        }
        if (!std::isfinite(envelope_))
            envelope_ = 0.0f;
        // 48 dB of level across the whole sweep, so quiet and loud parts both move it.
        const float envDb = 20.0f * std::log10(std::max(envelope_, 1.0e-6f));
        const float envNorm = std::clamp((envDb + 48.0f) / 48.0f, 0.0f, 1.0f);

        // The LFO: locked to the song's beats while it plays in sync, free-running otherwise.
        const double previousPhase = lfoPhase_;
        if (followsSong) {
            const double seconds = context.timelineStartSeconds + offset / sampleRate;
            const double beats = context.tempoMap->beatsAtSeconds(seconds);
            lfoPhase_ = beats / divisionBeats - std::floor(beats / divisionBeats);
        } else {
            lfoPhase_ += rateHz * count / sampleRate;
            lfoPhase_ -= std::floor(lfoPhase_);
        }
        if (lfoPhase_ < previousPhase) {
            random_ ^= random_ << 13;
            random_ ^= random_ >> 17;
            random_ ^= random_ << 5;
            lfoHeld_ =
                static_cast<float>(random_ & 0xffffff) / static_cast<float>(0xffffff) * 2.0f - 1.0f;
        }
        const float lfo = lfoValue(shape, lfoPhase_, lfoHeld_);

        const float octaves = lfoAmount * kLfoOctaves * lfo + envAmount * kEnvOctaves * envNorm;
        cutoffHz = std::clamp(baseHz * std::exp2(octaves), 20.0f, ceilingHz);
        if (sallenKey)
            cutoffHz = clampSallenKeyCutoffHz(cutoffHz, sampleRate, 20.0f);
        *cutoffZone = cutoffHz;

        for (int c = 0; c < channels; ++c)
            audioPtrs[static_cast<size_t>(c)] = context.audio.channel(c) + offset;
        sdk::ProcessContext chunk = context;
        chunk.audio = magda::BufferView(audioPtrs.data(), channels, count);
        if (context.sidechain) {
            for (int c = 0; c < keyChannels; ++c)
                keyPtrs[static_cast<size_t>(c)] = context.sidechain->channel(c) + offset;
            chunk.sidechain = magda::ConstBufferView(keyPtrs.data(), keyChannels, count);
        }
        chunk.timelineStartSeconds = context.timelineStartSeconds + offset / sampleRate;
        computeEngine(engineIndex, chunk);
    }

    *cutoffZone = baseHz;
    modulatedCutoffHz_.store(cutoffHz, std::memory_order_relaxed);
}

void Filter::beforeCompute(sdk::ProcessContext& context, int) {
    preSpectrumTap_.writeDownmix(context.audio);
    const int frames = std::min(context.numSamples(), dryFrames_);
    const int channels = std::min(context.audio.numChannels(), kMaxDryChannels);
    for (int channel = 0; channel < channels; ++channel)
        std::copy_n(context.audio.channel(channel), frames,
                    dry_.begin() + static_cast<std::ptrdiff_t>(channel) * dryFrames_);
}

void Filter::afterCompute(sdk::ProcessContext& context, int engineIndex) {
    // Resonance peaks are what it tames, so it runs after the filter and has no dsp zone.
    const float limitMix = std::clamp(parameterValue(kLimitSlot), 0.0f, 1.0f);
    if (limitMix > 0.0f) {
        const int channels = std::min(context.audio.numChannels(), engineOutputCount(engineIndex));
        for (int channel = 0; channel < channels; ++channel) {
            float* out = context.audio.channel(channel);
            for (int i = 0; i < context.numSamples(); ++i) {
                const float sample = out[i];
                out[i] = sanitise(sample + (std::tanh(sample) - sample) * limitMix);
            }
        }
    }

    const float mix = std::clamp(parameterValue(kMixSlot), 0.0f, 1.0f);
    if (mix < 1.0f) {
        const int frames = std::min(context.numSamples(), dryFrames_);
        const int channels = std::min(context.audio.numChannels(), kMaxDryChannels);
        for (int channel = 0; channel < channels; ++channel) {
            float* out = context.audio.channel(channel);
            const float* dry = dry_.data() + static_cast<std::ptrdiff_t>(channel) * dryFrames_;
            for (int i = 0; i < frames; ++i)
                out[i] = dry[i] + (out[i] - dry[i]) * mix;
        }
    }
    postSpectrumTap_.writeDownmix(context.audio);
}

}  // namespace magda::devices::faust
