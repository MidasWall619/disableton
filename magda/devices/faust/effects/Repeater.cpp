// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/Repeater.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace magda::devices::faust {

namespace {

constexpr double kHistorySeconds = 8.0;
constexpr float kEdgeSeconds = 0.0015f;  // each slice's fade in and out, against clicks

}  // namespace

Repeater::Repeater() {
    initEffect();
}

std::vector<SlotInfo> Repeater::slotInfos() const {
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
    infos[kIntervalSlot] = discrete("Interval", {"1/4", "1/2", "1 Bar", "2 Bars", "4 Bars"}, 2);
    infos[kOffsetSlot] = linear("Offset", "16ths", 0.0f, 63.0f, 8.0f);
    infos[kGridSlot] =
        discrete("Grid", {"1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2"}, 2);
    infos[kGateSlot] = linear("Gate", "16ths", 1.0f, 16.0f, 4.0f);
    infos[kChanceSlot] = linear("Chance", "", 0.0f, 1.0f, 1.0f);
    infos[kVariationSlot] = linear("Variation", "", 0.0f, 1.0f, 0.0f);
    infos[kDecaySlot] = linear("Decay", "", 0.0f, 1.0f, 0.0f);
    infos[kModeSlot] = discrete("Mode", {"Mix", "Insert", "Gate"}, 1);
    infos[kHoldSlot] = discrete("Hold", {"Off", "On"}, 0);
    infos[kVolumeSlot] = linear("Volume", "dB", -24.0f, 6.0f, 0.0f);
    return infos;
}

int Repeater::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

float Repeater::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

float Repeater::random() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return static_cast<float>(seed_ >> 8) * (1.0f / 16777216.0f);
}

void Repeater::onPrepare(double sampleRate, int) {
    const auto size = std::bit_ceil(static_cast<unsigned>(kHistorySeconds * sampleRate) + 8u);
    for (auto& line : history_)
        line.assign(size, 0.0f);
    mask_ = static_cast<int>(size) - 1;
    onReset();
}

void Repeater::onReset() {
    for (auto& line : history_)
        std::fill(line.begin(), line.end(), 0.0f);
    write_ = 0;
    freeBeats_ = 0.0;
    lastCycle_ = -1;
    wasHeld_ = false;
    active_ = false;
    wetLevel_ = 0.0f;
    repeatingFlag_.store(false, std::memory_order_relaxed);
}

void Repeater::startRepeat(double sliceBeats, double gateBeats) {
    const double secondsPerBeat = 60.0 / std::max(1.0f, currentBpm());
    const double rate = std::max(1.0, currentSampleRate());
    active_ = true;
    captureStart_ = write_;
    elapsed_ = 0;
    sliceSamples_ = std::clamp(static_cast<int>(sliceBeats * secondsPerBeat * rate), 16, mask_ / 2);
    remaining_ = static_cast<long long>(gateBeats * secondsPerBeat * rate);
}

void Repeater::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), 2);
    if (channels <= 0 || history_[0].empty())
        return;
    const double rate = std::max(1.0, currentSampleRate());
    const double bpm = std::max(1.0f, currentBpm());
    const double beatsPerSample = bpm / 60.0 / rate;

    const double interval = kIntervalBeats[static_cast<size_t>(choice(kIntervalSlot))];
    const double offset = std::fmod(std::round(real(kOffsetSlot)) * 0.25, interval);
    const int gridIndex = choice(kGridSlot);
    const double gateBeats = std::round(real(kGateSlot)) * 0.25;
    const float chance = real(kChanceSlot);
    const float variation = real(kVariationSlot);
    const float decay = real(kDecaySlot);
    const auto mode = static_cast<Mode>(choice(kModeSlot));
    const bool held = choice(kHoldSlot) == 1;
    const float volume = std::pow(10.0f, real(kVolumeSlot) / 20.0f);
    const auto edge = static_cast<float>(kEdgeSeconds * rate);
    const float glide = 1.0f - std::exp(-1.0f / (0.003f * static_cast<float>(rate)));

    // The song's beat at the block's start, or our own clock while stopped.
    const bool followsSong = context.isPlaying && context.tempoMap != nullptr;
    const double startBeats =
        followsSong ? context.tempoMap->beatsAtSeconds(context.timelineStartSeconds) : freeBeats_;

    const auto pickGrid = [&]() {
        int index = gridIndex;
        if (variation > 0.0f && random() < variation)
            index = std::max(0, gridIndex - 1 - static_cast<int>(random() * 2.0f));
        return kGridBeats[static_cast<size_t>(index)];
    };

    float* io[2] = {context.audio.channel(0), channels > 1 ? context.audio.channel(1) : nullptr};
    for (int i = 0; i < numSamples; ++i) {
        for (int c = 0; c < 2; ++c) {
            const float x = io[c] != nullptr ? io[c][i] : io[0][i];
            history_[static_cast<size_t>(c)][static_cast<size_t>(write_)] = x;
        }

        const double beat = startBeats + i * beatsPerSample;
        const auto cycle = static_cast<long long>(std::floor((beat - offset) / interval));
        if (held && !wasHeld_) {
            startRepeat(pickGrid(), 1.0e9);
        } else if (!held && wasHeld_) {
            remaining_ = 0;
        } else if (!held && cycle != lastCycle_ && lastCycle_ >= 0 && random() < chance) {
            startRepeat(pickGrid(), gateBeats);
        }
        lastCycle_ = cycle;
        wasHeld_ = held;

        float target = 0.0f;
        std::array<float, 2> wet{};
        if (active_ && remaining_ > 0) {
            const long long within = elapsed_ % sliceSamples_;
            const long long repeat = elapsed_ / sliceSamples_;
            const int read = (captureStart_ + static_cast<int>(within)) & mask_;
            // Fade each slice in and out over a millisecond and a half.
            const float rise = std::min(1.0f, static_cast<float>(within) / edge);
            const float fall =
                std::min(1.0f, static_cast<float>(sliceSamples_ - 1 - within) / edge);
            // The first pass is the live sound itself; fades only where a slice joins a repeat.
            const float window = repeat == 0 ? fall : std::min(rise, fall);
            const float level = std::pow(1.0f - decay, static_cast<float>(repeat)) * volume;
            for (int c = 0; c < 2; ++c)
                wet[static_cast<size_t>(c)] =
                    history_[static_cast<size_t>(c)][static_cast<size_t>(read)] * window * level;
            target = 1.0f;
            ++elapsed_;
            --remaining_;
        } else {
            active_ = false;
        }
        wetLevel_ += glide * (target - wetLevel_);

        for (int c = 0; c < channels; ++c) {
            const float dry = io[c][i];
            float out = dry;
            switch (mode) {
                case Mode::Mix:
                    out = dry + wetLevel_ * wet[static_cast<size_t>(c)] *
                                    (elapsed_ > sliceSamples_ ? 1.0f : 0.0f);
                    break;
                case Mode::Insert:
                    out = dry * (1.0f - wetLevel_) + wet[static_cast<size_t>(c)] * wetLevel_;
                    break;
                case Mode::Gate:
                    out = wet[static_cast<size_t>(c)] * wetLevel_;
                    break;
            }
            io[c][i] = std::isfinite(out) ? out : 0.0f;
        }
        write_ = (write_ + 1) & mask_;
    }
    // Carries on from the song's beat when the transport stops.
    freeBeats_ = startBeats + numSamples * beatsPerSample;
    repeatingFlag_.store(active_, std::memory_order_relaxed);
}

}  // namespace magda::devices::faust
