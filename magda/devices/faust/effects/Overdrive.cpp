// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/Overdrive.hpp"

#include <algorithm>
#include <cmath>

namespace magda::devices::faust {

namespace {

constexpr float kPi = 3.14159265358979f;

float flush(float x) {
    return std::abs(x) < 1.0e-15f ? 0.0f : x;
}

}  // namespace

Overdrive::Overdrive() {
    initEffect();
}

std::vector<SlotInfo> Overdrive::slotInfos() const {
    std::vector<SlotInfo> infos(kHostSlotCount);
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
    infos[kDriveSlot] = {.name = "Drive",
                         .scale = sdk::ParameterScale::Linear,
                         .minValue = 0.0f,
                         .maxValue = 1.0f,
                         .defaultValue = 0.5f};
    infos[kTightSlot] = logarithmic("Tight", "Hz", 20.0f, 1000.0f, 120.0f, 150.0f);
    infos[kToneSlot] = logarithmic("Tone", "Hz", 500.0f, 16000.0f, 4000.0f, 3000.0f);
    infos[kShapeSlot].name = "Shape";
    infos[kShapeSlot].scale = sdk::ParameterScale::Discrete;
    infos[kShapeSlot].choices = {"Soft", "Warm", "Hard"};
    infos[kShapeSlot].minValue = 0.0f;
    infos[kShapeSlot].maxValue = 2.0f;
    infos[kShapeSlot].defaultValue = 1.0f;
    infos[kMixSlot] = {.name = "Mix",
                       .scale = sdk::ParameterScale::Linear,
                       .minValue = 0.0f,
                       .maxValue = 1.0f,
                       .defaultValue = 1.0f};
    infos[kOutputSlot] = {.name = "Output",
                          .unit = "dB",
                          .scale = sdk::ParameterScale::Linear,
                          .minValue = -24.0f,
                          .maxValue = 12.0f,
                          .defaultValue = 0.0f};
    return infos;
}

int Overdrive::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

float Overdrive::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

void Overdrive::onPrepare(double, int) {
    onReset();
}

void Overdrive::onReset() {
    for (auto& shaper : shapers_)
        shaper.reset();
    hpS1_.fill(0.0f);
    hpS2_.fill(0.0f);
    lpS1_.fill(0.0f);
    lpS2_.fill(0.0f);
    primed_ = false;
}

void Overdrive::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), 2);
    if (channels <= 0)
        return;
    const auto rate = static_cast<float>(std::max(1.0, currentSampleRate()));

    // Drive: +6 to +46 dB into the shaper; the makeup brings a clipped signal back near the input.
    const float driveTarget = std::pow(10.0f, (6.0f + real(kDriveSlot) * 40.0f) / 20.0f);
    const float mixTarget = real(kMixSlot);
    const float outputTarget = std::pow(10.0f, real(kOutputSlot) / 20.0f);
    const auto curve = static_cast<AdaaShaper::Curve>(choice(kShapeSlot));
    const float hpG = std::tan(kPi * std::min(real(kTightSlot), rate * 0.45f) / rate);
    const float lpG = std::tan(kPi * std::min(real(kToneSlot), rate * 0.45f) / rate);
    const float k = std::sqrt(2.0f);
    const float glide = 1.0f - std::exp(-1.0f / (0.02f * rate));

    if (!primed_) {
        driveGain_ = driveTarget;
        mixGain_ = mixTarget;
        outputGain_ = outputTarget;
        primed_ = true;
    }
    for (auto& shaper : shapers_)
        shaper.setCurve(curve);

    for (int c = 0; c < channels; ++c) {
        float* samples = context.audio.channel(c);
        float drive = driveGain_, mix = mixGain_, output = outputGain_;
        auto& hs1 = hpS1_[static_cast<size_t>(c)];
        auto& hs2 = hpS2_[static_cast<size_t>(c)];
        auto& ls1 = lpS1_[static_cast<size_t>(c)];
        auto& ls2 = lpS2_[static_cast<size_t>(c)];
        auto& shaper = shapers_[static_cast<size_t>(c)];
        for (int i = 0; i < numSamples; ++i) {
            drive += glide * (driveTarget - drive);
            mix += glide * (mixTarget - mix);
            output += glide * (outputTarget - output);
            const float dry = samples[i];

            // Tight: a 12 dB/oct high-pass before the clipper.
            const float hpIn = dry;
            const float hp = (hpIn - (hpG + k) * hs1 - hs2) / (1.0f + hpG * (hpG + k));
            const float bp = hpG * hp + hs1;
            const float lpOfHp = hpG * bp + hs2;
            hs1 = flush(hpG * hp + bp);
            hs2 = flush(hpG * bp + lpOfHp);

            float y = shaper.process(hp * drive) * 0.5f;

            // Tone: a 12 dB/oct low-pass after it.
            const float h2 = (y - (lpG + k) * ls1 - ls2) / (1.0f + lpG * (lpG + k));
            const float b2 = lpG * h2 + ls1;
            const float l2 = lpG * b2 + ls2;
            ls1 = flush(lpG * h2 + b2);
            ls2 = flush(lpG * b2 + l2);
            y = l2;

            const float out = (dry + mix * (y - dry)) * output;
            samples[i] = std::isfinite(out) ? std::clamp(out, -4.0f, 4.0f) : 0.0f;
        }
        if (c == channels - 1) {
            driveGain_ = drive;
            mixGain_ = mix;
            outputGain_ = output;
        }
    }
}

}  // namespace magda::devices::faust
