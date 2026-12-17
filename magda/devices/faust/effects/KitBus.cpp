// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/KitBus.hpp"

#include <algorithm>
#include <cmath>

namespace magda::devices::faust {

namespace {

constexpr float kPi = 3.14159265358979f;

float tptLowPass(float x, float g, float k, float& s1, float& s2) {
    const float hp = (x - (g + k) * s1 - s2) / (1.0f + g * (g + k));
    const float bp = g * hp + s1;
    const float lp = g * bp + s2;
    s1 = g * hp + bp;
    s2 = g * bp + lp;
    return lp;
}

float flush(float x) {
    return std::abs(x) < 1.0e-15f ? 0.0f : x;
}

float coefficient(float seconds, float rate) {
    return 1.0f - std::exp(-1.0f / (std::max(1.0e-5f, seconds) * rate));
}

}  // namespace

KitBus::KitBus() {
    initEffect();
}

std::vector<SlotInfo> KitBus::slotInfos() const {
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
    const auto logarithmic = [](std::string name, std::string unit, float lo, float hi, float def,
                                float anchor) {
        return SlotInfo{.name = std::move(name),
                        .unit = std::move(unit),
                        .scale = sdk::ParameterScale::Logarithmic,
                        .minValue = lo,
                        .maxValue = hi,
                        .defaultValue = def,
                        .scaleAnchor = anchor};
    };
    infos[kCompressSlot] = discrete("Compress", {"Off", "On"}, 0);
    infos[kDriveSlot] = linear("Drive", "", 0.0f, 1.0f, 0.2f);
    infos[kCrunchSlot] = discrete("Crunch", {"Soft", "Warm", "Hard"}, 0);
    infos[kTransientsSlot] = linear("Transients", "", -1.0f, 1.0f, 0.0f);
    infos[kDampSlot] = logarithmic("Damp", "Hz", 1000.0f, 20000.0f, 20000.0f, 6000.0f);
    infos[kBoomSlot] = linear("Boom", "", 0.0f, 1.0f, 0.0f);
    infos[kBoomFreqSlot] = logarithmic("Boom Freq", "Hz", 30.0f, 120.0f, 55.0f, 60.0f);
    infos[kBoomDecaySlot] = linear("Boom Decay", "", 0.0f, 1.0f, 0.5f);
    infos[kMixSlot] = linear("Mix", "", 0.0f, 1.0f, 1.0f);
    infos[kOutputSlot] = linear("Output", "dB", -24.0f, 12.0f, 0.0f);
    return infos;
}

int KitBus::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

float KitBus::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

void KitBus::onPrepare(double, int) {
    onReset();
}

void KitBus::onReset() {
    for (auto& shaper : shapers_)
        shaper.reset();
    compEnvelope_ = 0.0f;
    fastEnv_.fill(0.0f);
    slowEnv_.fill(0.0f);
    dampS1_.fill(0.0f);
    dampS2_.fill(0.0f);
    lowS1_ = lowS2_ = 0.0f;
    boomY1_ = boomY2_ = 0.0f;
    primed_ = false;
}

void KitBus::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), 2);
    if (channels <= 0)
        return;
    const auto rate = static_cast<float>(std::max(1.0, currentSampleRate()));

    const bool compress = choice(kCompressSlot) == 1;
    const float drive = real(kDriveSlot);
    const auto curve = static_cast<AdaaShaper::Curve>(choice(kCrunchSlot));
    const float transients = real(kTransientsSlot);
    const float dampHz = std::min(real(kDampSlot), rate * 0.45f);
    const float boom = real(kBoomSlot);
    const float boomHz = real(kBoomFreqSlot);
    // Boom Decay: 60 ms to 1.5 s to fall 60 dB.
    const float boomSeconds = 0.06f * std::pow(25.0f, real(kBoomDecaySlot));
    const float mixTarget = real(kMixSlot);
    const float outputTarget = std::pow(10.0f, real(kOutputSlot) / 20.0f);

    // Drive: up to +30 dB in, with the level brought back so more drive means more grit, not
    // just louder.
    const float driveGain = std::pow(10.0f, drive * 30.0f / 20.0f);
    const float makeup = 1.0f / std::pow(driveGain, 0.6f);

    const bool damping = dampHz < rate * 0.44f && dampHz < 19900.0f;
    const float dampG = std::tan(kPi * dampHz / rate);
    const float lowG = std::tan(kPi * std::min(boomHz * 2.0f, rate * 0.45f) / rate);
    const float k = std::sqrt(2.0f);

    const float w = 2.0f * kPi * boomHz / rate;
    const float radius = std::pow(10.0f, -3.0f / (boomSeconds * rate));
    const float a1 = 2.0f * radius * std::cos(w);
    const float a2 = -radius * radius;

    const float compAttack = coefficient(0.003f, rate);
    const float compRelease = coefficient(0.12f, rate);
    const float fastAttack = coefficient(0.0005f, rate);
    const float fastRelease = coefficient(0.02f, rate);
    const float slowAttack = coefficient(0.015f, rate);
    const float slowRelease = coefficient(0.2f, rate);

    if (!primed_) {
        mixGain_ = mixTarget;
        outputGain_ = outputTarget;
        for (auto& shaper : shapers_)
            shaper.setCurve(curve);
        primed_ = true;
    }
    for (auto& shaper : shapers_)
        shaper.setCurve(curve);
    const float glide = coefficient(0.02f, rate);

    float* left = context.audio.channel(0);
    float* right = channels > 1 ? context.audio.channel(1) : nullptr;
    float boomPeak = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        mixGain_ += glide * (mixTarget - mixGain_);
        outputGain_ += glide * (outputTarget - outputGain_);
        const std::array<float, 2> dry{left[i], right != nullptr ? right[i] : left[i]};
        std::array<float, 2> wet = dry;

        // Glue: 4:1 above -18 dB, linked, with its makeup.
        if (compress) {
            const float peak = std::max(std::abs(wet[0]), std::abs(wet[1]));
            compEnvelope_ +=
                (peak > compEnvelope_ ? compAttack : compRelease) * (peak - compEnvelope_);
            const float levelDb = 20.0f * std::log10(std::max(compEnvelope_, 1.0e-6f));
            const float overDb = std::max(0.0f, levelDb + 18.0f);
            const float gain = std::pow(10.0f, (-overDb * 0.75f + 6.0f) / 20.0f);
            wet[0] *= gain;
            wet[1] *= gain;
        }

        for (int c = 0; c < channels; ++c) {
            auto& x = wet[static_cast<size_t>(c)];
            if (drive > 0.0f)
                x = shapers_[static_cast<size_t>(c)].process(x * driveGain) * makeup;

            // Transients: the fast envelope over the slow one is the hit's attack.
            const float a = std::abs(x);
            auto& fast = fastEnv_[static_cast<size_t>(c)];
            auto& slow = slowEnv_[static_cast<size_t>(c)];
            fast += (a > fast ? fastAttack : fastRelease) * (a - fast);
            slow += (a > slow ? slowAttack : slowRelease) * (a - slow);
            if (transients != 0.0f) {
                const float ratio = (fast + 1.0e-6f) / (slow + 1.0e-6f);
                x *= std::clamp(std::pow(ratio, transients * 1.5f), 0.25f, 4.0f);
            }

            if (damping)
                x = tptLowPass(x, dampG, k, dampS1_[static_cast<size_t>(c)],
                               dampS2_[static_cast<size_t>(c)]);
        }

        // Boom: low hits excite a tuned resonator, which rings for Boom Decay.
        if (boom > 0.0f) {
            const float low = tptLowPass(0.5f * (dry[0] + dry[1]), lowG, k, lowS1_, lowS2_);
            const float excite = low * (1.0f - radius) * 4.0f;
            const float y = flush(a1 * boomY1_ + a2 * boomY2_ + excite);
            boomY2_ = boomY1_;
            boomY1_ = y;
            const float ring = std::clamp(y, -2.0f, 2.0f) * boom * 2.0f;
            wet[0] += ring;
            wet[1] += ring;
            boomPeak = std::max(boomPeak, std::abs(ring));
        }

        for (int c = 0; c < channels; ++c) {
            float y = dry[static_cast<size_t>(c)] +
                      mixGain_ * (wet[static_cast<size_t>(c)] - dry[static_cast<size_t>(c)]);
            y = std::clamp(y * outputGain_, -4.0f, 4.0f);
            (c == 0 ? left : right)[i] = std::isfinite(y) ? y : 0.0f;
        }
        for (int c = 0; c < channels; ++c) {
            dampS1_[static_cast<size_t>(c)] = flush(dampS1_[static_cast<size_t>(c)]);
            dampS2_[static_cast<size_t>(c)] = flush(dampS2_[static_cast<size_t>(c)]);
        }
    }
    lowS1_ = flush(lowS1_);
    lowS2_ = flush(lowS2_);
    boomLevel_.store(std::min(1.0f, boomPeak), std::memory_order_relaxed);
}

}  // namespace magda::devices::faust
