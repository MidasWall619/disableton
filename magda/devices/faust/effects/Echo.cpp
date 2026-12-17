// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/Echo.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace magda::devices::faust {

namespace {

constexpr float kPi = 3.14159265358979f;

float dbToGain(float db) {
    return std::pow(10.0f, db / 20.0f);
}

float tptHighPass(float x, float g, float k, float& s1, float& s2) {
    const float hp = (x - (g + k) * s1 - s2) / (1.0f + g * (g + k));
    const float bp = g * hp + s1;
    const float lp = g * bp + s2;
    s1 = g * hp + bp;
    s2 = g * bp + lp;
    return hp;
}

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

}  // namespace

Echo::Echo() {
    initEffect();
}

std::vector<SlotInfo> Echo::slotInfos() const {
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
    const std::vector<std::string> divisions{"1/32", "1/16T", "1/16",  "1/16D",    "1/8T",
                                             "1/8",  "1/8D",  "1/4T",  "1/4",      "1/4D",
                                             "1/2",  "1/2D",  "1 Bar", "1.5 Bars", "2 Bars"};

    infos[kSyncSlot] = discrete("Sync", {"Off", "On"}, 1);
    infos[kTimeLeftSlot] = logarithmic("Time L", "ms", 1.0f, 4000.0f, 375.0f, 300.0f);
    infos[kTimeRightSlot] = logarithmic("Time R", "ms", 1.0f, 4000.0f, 375.0f, 300.0f);
    infos[kDivisionLeftSlot] = discrete("Division L", divisions, 6);  // 1/8D
    infos[kDivisionRightSlot] = discrete("Division R", divisions, 6);
    infos[kLinkSlot] = discrete("Link", {"Off", "On"}, 1);
    infos[kModeSlot] = discrete("Mode", {"Stereo", "Ping Pong"}, 0);
    infos[kFeedbackSlot] = linear("Feedback", "", 0.0f, 1.0f, 0.4f);
    infos[kLowCutSlot] = logarithmic("Low Cut", "Hz", 20.0f, 2000.0f, 80.0f, 200.0f);
    infos[kHighCutSlot] = logarithmic("High Cut", "Hz", 500.0f, 20000.0f, 8000.0f, 4000.0f);
    infos[kWobbleSlot] = linear("Wobble", "", 0.0f, 1.0f, 0.0f);
    infos[kWobbleRateSlot] = logarithmic("Wobble Rate", "Hz", 0.1f, 8.0f, 0.6f, 1.0f);
    infos[kDriveSlot] = linear("Drive", "", 0.0f, 1.0f, 0.0f);
    infos[kDuckingSlot] = linear("Ducking", "", 0.0f, 1.0f, 0.0f);
    infos[kFreezeSlot] = discrete("Freeze", {"Off", "On"}, 0);
    infos[kWidthSlot] = linear("Width", "", 0.0f, 200.0f, 100.0f);
    infos[kMixSlot] = linear("Mix", "", 0.0f, 1.0f, 0.35f);
    infos[kOutputSlot] = linear("Output", "dB", -24.0f, 12.0f, 0.0f);
    return infos;
}

int Echo::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

float Echo::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

std::array<double, 2> Echo::delaySeconds() const {
    const bool synced = choice(kSyncSlot) == 1;
    const bool linked = choice(kLinkSlot) == 1;
    const double secondsPerBeat = 60.0 / std::max(1.0f, currentBpm());
    std::array<double, 2> seconds{};
    for (int side = 0; side < 2; ++side) {
        const int source = linked ? 0 : side;
        seconds[static_cast<size_t>(side)] =
            synced ? secondsPerBeat * kDivisionBeats[static_cast<size_t>(choice(
                                          source == 0 ? kDivisionLeftSlot : kDivisionRightSlot))]
                   : real(source == 0 ? kTimeLeftSlot : kTimeRightSlot) * 0.001;
        seconds[static_cast<size_t>(side)] =
            std::clamp(seconds[static_cast<size_t>(side)], 0.001, kMaxSeconds - 0.05);
    }
    return seconds;
}

void Echo::onPrepare(double sampleRate, int) {
    const int size = static_cast<int>(
        std::bit_ceil(static_cast<unsigned>(kMaxSeconds * std::max(1.0, sampleRate)) + 8u));
    for (auto& line : lines_)
        line.assign(static_cast<size_t>(size), 0.0f);
    mask_ = size - 1;
    onReset();
}

void Echo::onReset() {
    for (auto& line : lines_)
        std::fill(line.begin(), line.end(), 0.0f);
    write_ = 0;
    primed_ = false;
    hpS1_.fill(0.0f);
    hpS2_.fill(0.0f);
    lpS1_.fill(0.0f);
    lpS2_.fill(0.0f);
    duckEnvelope_ = 0.0f;
    wowPhase_ = flutterPhase_ = 0.0;
}

float Echo::read(int channel, float delaySamples) const {
    // Four-point Hermite, so a gliding or wobbling head stays clean.
    const auto& line = lines_[static_cast<size_t>(channel)];
    const float position = static_cast<float>(write_) - delaySamples;
    const float base = std::floor(position);
    const float t = position - base;
    const int i = static_cast<int>(base);
    const float xm1 = line[static_cast<size_t>((i - 1) & mask_)];
    const float x0 = line[static_cast<size_t>(i & mask_)];
    const float x1 = line[static_cast<size_t>((i + 1) & mask_)];
    const float x2 = line[static_cast<size_t>((i + 2) & mask_)];
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

void Echo::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), 2);
    if (channels <= 0 || lines_[0].empty())
        return;
    const double sampleRate = std::max(1.0, currentSampleRate());
    const auto rate = static_cast<float>(sampleRate);

    const auto seconds = delaySeconds();
    const std::array<float, 2> target{static_cast<float>(seconds[0] * sampleRate),
                                      static_cast<float>(seconds[1] * sampleRate)};
    const bool pingPong = static_cast<Mode>(choice(kModeSlot)) == Mode::PingPong;
    const bool frozen = choice(kFreezeSlot) == 1;
    const float feedbackTarget = frozen ? 1.0f : std::clamp(real(kFeedbackSlot), 0.0f, 1.0f);
    const float drive = real(kDriveSlot);
    const float wobble = real(kWobbleSlot);
    const float wowStep = 2.0f * kPi * real(kWobbleRateSlot) / rate;
    const float flutterStep = 2.0f * kPi * 6.5f / rate;
    const float wowDepth = wobble * 0.004f * rate;       // up to 4 ms
    const float flutterDepth = wobble * 0.0004f * rate;  // up to 0.4 ms
    const float k = std::sqrt(2.0f);
    const float gHp = std::tan(kPi * std::min(real(kLowCutSlot), rate * 0.45f) / rate);
    const float gLp = std::tan(kPi * std::min(real(kHighCutSlot), rate * 0.45f) / rate);
    const float ducking = real(kDuckingSlot);
    const float mixTarget = std::clamp(real(kMixSlot), 0.0f, 1.0f);
    const float widthTarget = real(kWidthSlot) / 100.0f;
    const float outputTarget = dbToGain(real(kOutputSlot));
    // A change of time glides over about a fifth of a second, as a tape speed change would.
    const float glide = 1.0f - std::exp(-1.0f / (0.2f * rate));
    const float smooth = 1.0f - std::exp(-1.0f / (0.02f * rate));
    const float duckAttack = 1.0f - std::exp(-1.0f / (0.005f * rate));
    const float duckRelease = 1.0f - std::exp(-1.0f / (0.25f * rate));
    const float driveGain = 1.0f + 6.0f * drive;
    if (!primed_) {
        // The first block starts where the controls are, not glides to them.
        delay_ = target;
        feedbackGain_ = feedbackTarget;
        mixGain_ = mixTarget;
        widthGain_ = widthTarget;
        outputGain_ = outputTarget;
        primed_ = true;
    }

    float* left = context.audio.channel(0);
    float* right = channels > 1 ? context.audio.channel(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
        const float dryL = left[i];
        const float dryR = right != nullptr ? right[i] : dryL;

        for (int c = 0; c < 2; ++c)
            delay_[static_cast<size_t>(c)] +=
                (target[static_cast<size_t>(c)] - delay_[static_cast<size_t>(c)]) * glide;

        wowPhase_ += wowStep;
        flutterPhase_ += flutterStep;
        if (wowPhase_ > 2.0 * kPi)
            wowPhase_ -= 2.0 * kPi;
        if (flutterPhase_ > 2.0 * kPi) {
            flutterPhase_ -= 2.0 * kPi;
            random_ ^= random_ << 13;
            random_ ^= random_ >> 17;
            random_ ^= random_ << 5;
            flutterNoise_ = static_cast<float>(random_ & 0xffff) / 65535.0f;
        }
        const float offset = wowDepth * (1.0f + static_cast<float>(std::sin(wowPhase_))) +
                             flutterDepth * (0.5f + 0.5f * flutterNoise_) *
                                 (1.0f + static_cast<float>(std::sin(flutterPhase_)));

        std::array<float, 2> heard{};
        for (int c = 0; c < 2; ++c)
            heard[static_cast<size_t>(c)] =
                read(c, std::max(4.0f, delay_[static_cast<size_t>(c)] + offset));

        feedbackGain_ += (feedbackTarget - feedbackGain_) * smooth;
        mixGain_ += (mixTarget - mixGain_) * smooth;
        widthGain_ += (widthTarget - widthGain_) * smooth;
        outputGain_ += (outputTarget - outputGain_) * smooth;

        // The loop: what each head hears, shaped, fed back with the new input.
        std::array<float, 2> returned{};
        for (int c = 0; c < 2; ++c) {
            float x = heard[static_cast<size_t>(c)];
            if (!frozen) {
                x = tptHighPass(x, gHp, k, hpS1_[static_cast<size_t>(c)],
                                hpS2_[static_cast<size_t>(c)]);
                x = tptLowPass(x, gLp, k, lpS1_[static_cast<size_t>(c)],
                               lpS2_[static_cast<size_t>(c)]);
                if (drive > 0.0f)
                    x = std::tanh(x * driveGain) /
                        driveGain;  // unity when quiet, squashed when loud
            }
            returned[static_cast<size_t>(c)] = x * feedbackGain_;
        }
        const float inL = frozen ? 0.0f : dryL;
        const float inR = frozen ? 0.0f : dryR;
        float writeL, writeR;
        if (pingPong) {
            // The input enters on the left; each side feeds the other.
            writeL = 0.5f * (inL + inR) + returned[1];
            writeR = returned[0];
        } else {
            writeL = inL + returned[0];
            writeR = inR + returned[1];
        }
        // A loop above unity is held just short of running away.
        lines_[0][static_cast<size_t>(write_)] = flush(std::clamp(writeL, -4.0f, 4.0f));
        lines_[1][static_cast<size_t>(write_)] = flush(std::clamp(writeR, -4.0f, 4.0f));
        write_ = (write_ + 1) & mask_;

        float wetL = heard[0];
        float wetR = heard[1];
        const float mid = 0.5f * (wetL + wetR);
        const float side = 0.5f * (wetL - wetR) * widthGain_;
        wetL = mid + side;
        wetR = mid - side;

        const float level = std::max(std::abs(dryL), std::abs(dryR));
        duckEnvelope_ +=
            (level > duckEnvelope_ ? duckAttack : duckRelease) * (level - duckEnvelope_);
        float duckGain = 1.0f;
        if (ducking > 0.0f) {
            const float levelDb = 20.0f * std::log10(std::max(duckEnvelope_, 1.0e-6f));
            duckGain =
                dbToGain(-30.0f * ducking * std::clamp((levelDb + 48.0f) / 48.0f, 0.0f, 1.0f));
        }

        left[i] = sanitise((dryL * (1.0f - mixGain_) + wetL * mixGain_ * duckGain) * outputGain_);
        if (right != nullptr)
            right[i] =
                sanitise((dryR * (1.0f - mixGain_) + wetR * mixGain_ * duckGain) * outputGain_);
    }
}

}  // namespace magda::devices::faust
