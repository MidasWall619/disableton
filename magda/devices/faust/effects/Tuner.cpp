// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/Tuner.hpp"

#include <algorithm>
#include <cmath>

namespace magda::devices::faust {

namespace {

constexpr float kThreshold = 0.15f;
constexpr float kMinHz = 30.0f;
constexpr float kMaxHz = 1500.0f;
constexpr float kSilence = 1.0e-4f;  // RMS below this reads as no pitch

}  // namespace

Tuner::Tuner() {
    initEffect();
}

std::vector<SlotInfo> Tuner::slotInfos() const {
    std::vector<SlotInfo> infos(kHostSlotCount);
    infos[kReferenceSlot] = {.name = "Reference",
                             .unit = "Hz",
                             .scale = sdk::ParameterScale::Linear,
                             .minValue = 415.0f,
                             .maxValue = 466.0f,
                             .defaultValue = 440.0f};
    infos[kMuteSlot].name = "Mute";
    infos[kMuteSlot].scale = sdk::ParameterScale::Discrete;
    infos[kMuteSlot].choices = {"Off", "On"};
    infos[kMuteSlot].minValue = 0.0f;
    infos[kMuteSlot].maxValue = 1.0f;
    infos[kMuteSlot].defaultValue = 0.0f;
    return infos;
}

float Tuner::detect(const float* x, int size, float rate, float minHz, float maxHz) {
    const int maxLag = std::min(size / 2, static_cast<int>(rate / minHz));
    const int minLag = std::max(2, static_cast<int>(rate / maxHz));
    const int window = size - maxLag;
    if (window <= 0 || maxLag <= minLag + 2)
        return 0.0f;

    double energy = 0.0;
    for (int j = 0; j < size; ++j)
        energy += x[j] * x[j];
    if (std::sqrt(energy / size) < kSilence)
        return 0.0f;

    // The cumulative-mean-normalised difference, and the first dip under the threshold.
    double running = 0.0;
    int found = -1;
    float dip = 1.0f;
    for (int lag = 1; lag <= maxLag; ++lag) {
        double d = 0.0;
        for (int j = 0; j < window; ++j) {
            const double diff = x[j] - x[j + lag];
            d += diff * diff;
        }
        running += d;
        const float normalised = running > 0.0 ? static_cast<float>(d * lag / running) : 1.0f;
        if (found < 0 && lag >= minLag && normalised < kThreshold) {
            found = lag;
            dip = normalised;
        } else if (found >= 0) {
            if (normalised >= dip)
                break;  // past the bottom of the first dip
            found = lag;
            dip = normalised;
        }
    }
    if (found < 0)
        return 0.0f;
    // Refine between samples: the lag, read with interpolation, where the difference is least.
    const auto differenceAt = [&](double lag) {
        const int whole = static_cast<int>(lag);
        const double t = lag - whole;
        double d = 0.0;
        for (int j = 0; j < window; ++j) {
            const double shifted = x[j + whole] + t * (x[j + whole + 1] - x[j + whole]);
            const double diff = x[j] - shifted;
            d += diff * diff;
        }
        return d;
    };
    double lo = std::max(1.0, found - 1.0), hi = std::min(maxLag - 1.0, found + 1.0);
    for (int step = 0; step < 24; ++step) {
        const double a = lo + (hi - lo) / 3.0, b = hi - (hi - lo) / 3.0;
        if (differenceAt(a) < differenceAt(b))
            hi = b;
        else
            lo = a;
    }
    return static_cast<float>(rate / (0.5 * (lo + hi)));
}

void Tuner::onPrepare(double, int) {
    ring_.assign(kWindow, 0.0f);
    scratch_.assign(kWindow, 0.0f);
    onReset();
}

void Tuner::onReset() {
    std::fill(ring_.begin(), ring_.end(), 0.0f);
    write_ = 0;
    phase_ = 0;
    accumulator_ = 0.0f;
    sinceAnalysis_ = 0;
    pitchHz_.store(0.0f, std::memory_order_relaxed);
}

void Tuner::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = context.audio.numChannels();
    if (channels <= 0 || ring_.empty())
        return;
    const auto decimatedRate = static_cast<float>(std::max(1.0, currentSampleRate()) / kDecimation);
    const int hop = kWindow / 4;

    for (int i = 0; i < numSamples; ++i) {
        float mono = 0.0f;
        for (int c = 0; c < std::min(channels, 2); ++c)
            mono += context.audio.channel(c)[i];
        // Averaging each group of four is a gentle anti-alias for a 30 Hz to 1.5 kHz search.
        accumulator_ += mono;
        if (++phase_ < kDecimation)
            continue;
        ring_[static_cast<size_t>(write_)] = accumulator_ / (kDecimation * 2.0f);
        write_ = (write_ + 1) % kWindow;
        phase_ = 0;
        accumulator_ = 0.0f;
        if (++sinceAnalysis_ >= hop) {
            sinceAnalysis_ = 0;
            for (int j = 0; j < kWindow; ++j)
                scratch_[static_cast<size_t>(j)] =
                    ring_[static_cast<size_t>((write_ + j) % kWindow)];
            pitchHz_.store(detect(scratch_.data(), kWindow, decimatedRate, kMinHz, kMaxHz),
                           std::memory_order_relaxed);
        }
    }

    if (parameterValue(kMuteSlot) >= 0.5f)
        for (int c = 0; c < channels; ++c)
            std::fill(context.audio.channel(c), context.audio.channel(c) + numSamples, 0.0f);
}

}  // namespace magda::devices::faust
