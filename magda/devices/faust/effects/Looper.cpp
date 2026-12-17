// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/Looper.hpp"

#include <algorithm>
#include <cmath>

namespace magda::devices::faust {

namespace {

constexpr float kSeamSeconds = 0.004f;  // fade across the loop's join

}  // namespace

Looper::Looper() {
    initEffect();
}

std::vector<SlotInfo> Looper::slotInfos() const {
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
    infos[kStateSlot] = discrete("State", {"Stop", "Record", "Play", "Overdub", "Clear"}, 0);
    infos[kLengthSlot] = discrete("Length", {"Free", "1 Bar", "2 Bars", "4 Bars", "8 Bars"}, 0);
    infos[kSpeedSlot] = discrete("Speed", {"Half", "Normal", "Double"}, 1);
    infos[kReverseSlot] = discrete("Reverse", {"Off", "On"}, 0);
    infos[kFeedbackSlot] = {.name = "Feedback",
                            .scale = sdk::ParameterScale::Linear,
                            .minValue = 0.0f,
                            .maxValue = 1.0f,
                            .defaultValue = 1.0f};
    infos[kInputSlot] = discrete("Input", {"Pass", "Mute"}, 0);
    infos[kVolumeSlot] = {.name = "Volume",
                          .unit = "dB",
                          .scale = sdk::ParameterScale::Linear,
                          .minValue = -24.0f,
                          .maxValue = 6.0f,
                          .defaultValue = 0.0f};
    return infos;
}

int Looper::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

float Looper::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

void Looper::onPrepare(double sampleRate, int) {
    capacity_ = static_cast<int>(kMaxSeconds * std::max(1.0, sampleRate));
    for (auto& channel : buffer_)
        channel.assign(static_cast<size_t>(capacity_), 0.0f);
    onReset();
}

void Looper::onReset() {
    for (auto& channel : buffer_)
        std::fill(channel.begin(), channel.end(), 0.0f);
    length_ = 0;
    recording_ = false;
    targetLength_ = 0;
    play_ = 0.0;
    previous_ = State::Stop;
    loopGain_ = 0.0f;
    loopSeconds_.store(0.0f, std::memory_order_relaxed);
    position_.store(0.0f, std::memory_order_relaxed);
}

float Looper::read(int channel, double at) const {
    const auto& line = buffer_[static_cast<size_t>(channel)];
    const int i = static_cast<int>(std::floor(at));
    const float t = static_cast<float>(at - i);
    const int a = ((i % length_) + length_) % length_;
    const int b = (a + 1) % length_;
    return line[static_cast<size_t>(a)] +
           t * (line[static_cast<size_t>(b)] - line[static_cast<size_t>(a)]);
}

void Looper::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), 2);
    if (channels <= 0 || capacity_ <= 0)
        return;
    const double rate = std::max(1.0, currentSampleRate());

    const auto state = static_cast<State>(choice(kStateSlot));
    static constexpr double kBars[] = {0.0, 1.0, 2.0, 4.0, 8.0};
    const double bars = kBars[choice(kLengthSlot)];
    static constexpr double kSpeeds[] = {0.5, 1.0, 2.0};
    const double speed = kSpeeds[choice(kSpeedSlot)] * (choice(kReverseSlot) == 1 ? -1.0 : 1.0);
    const float feedback = real(kFeedbackSlot);
    const bool passInput = choice(kInputSlot) == 0;
    const float volume = std::pow(10.0f, real(kVolumeSlot) / 20.0f);
    const float glide = 1.0f - std::exp(-1.0f / (0.005f * static_cast<float>(rate)));
    const auto seam = static_cast<double>(kSeamSeconds * rate);

    if (state != previous_) {
        if (state == State::Clear) {
            for (auto& channel : buffer_)
                std::fill(channel.begin(), channel.begin() + std::max(length_, 0), 0.0f);
            length_ = 0;
            recording_ = false;
        } else if (state == State::Record && length_ == 0) {
            recording_ = true;
            play_ = 0.0;
            const double beatsPerBar = 4.0;
            targetLength_ = bars > 0.0 ? static_cast<int>(bars * beatsPerBar * 60.0 /
                                                          std::max(1.0f, currentBpm()) * rate)
                                       : 0;
            targetLength_ = std::min(targetLength_, capacity_);
        } else if (recording_ && state != State::Record) {
            recording_ = false;  // a free loop ends where recording stopped
            play_ = 0.0;
        }
        if (state == State::Stop)
            play_ = 0.0;
        previous_ = state;
    }

    float* io[2] = {context.audio.channel(0), channels > 1 ? context.audio.channel(1) : nullptr};
    for (int i = 0; i < numSamples; ++i) {
        const std::array<float, 2> in{io[0][i], io[1] != nullptr ? io[1][i] : io[0][i]};
        std::array<float, 2> loop{};
        float target = 0.0f;

        if (recording_) {
            // The first pass: write and pass through; the loop isn't heard yet.
            for (int c = 0; c < 2; ++c)
                buffer_[static_cast<size_t>(c)][static_cast<size_t>(length_)] =
                    in[static_cast<size_t>(c)];
            ++length_;
            if ((targetLength_ > 0 && length_ >= targetLength_) || length_ >= capacity_) {
                recording_ = false;  // a set length ends the pass by itself, then plays
                play_ = 0.0;
            }
        } else if (length_ > 0 && state != State::Stop && state != State::Clear) {
            for (int c = 0; c < 2; ++c)
                loop[static_cast<size_t>(c)] = read(c, play_);
            // Fade across the join so the end meets the start without a click.
            const double fromEdge = std::min(play_, static_cast<double>(length_) - play_);
            const float window = static_cast<float>(std::min(1.0, fromEdge / seam + 0.5));
            for (auto& x : loop)
                x *= window;
            target = 1.0f;

            const bool layering = state == State::Overdub || state == State::Record;
            if (layering) {
                const int at = std::clamp(static_cast<int>(play_), 0, length_ - 1);
                for (int c = 0; c < 2; ++c) {
                    auto& cell = buffer_[static_cast<size_t>(c)][static_cast<size_t>(at)];
                    cell = cell * feedback + in[static_cast<size_t>(c)];
                }
            }
            play_ += speed;
            const auto length = static_cast<double>(length_);
            if (play_ >= length)
                play_ -= length;
            if (play_ < 0.0)
                play_ += length;
        }
        loopGain_ += glide * (target - loopGain_);

        for (int c = 0; c < channels; ++c) {
            const float dry = passInput ? in[static_cast<size_t>(c)] : 0.0f;
            const float out = dry + loop[static_cast<size_t>(c)] * loopGain_ * volume;
            io[c][i] = std::isfinite(out) ? out : 0.0f;
        }
    }
    loopSeconds_.store(static_cast<float>(length_ / rate), std::memory_order_relaxed);
    position_.store(length_ > 0 && !recording_ ? static_cast<float>(play_ / length_) : 0.0f,
                    std::memory_order_relaxed);
}

}  // namespace magda::devices::faust
