// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: Live-style Beats warping, for drums.

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

#include "clip/ClipStretcher.hpp"
#include "disableton/StretchModes.hpp"

namespace disableton {

/**
 * @brief Finds drum hits in a stream of audio: a fast loudness envelope jumping well above a slow
 *        one, at least @ref kMinGapSeconds apart.
 *
 * Sample by sample and allocation-free, for the audio thread. Positions are whatever the caller
 * counts in; an onset is reported a little before the jump, so a slice starts with the attack.
 */
class OnsetDetector {
  public:
    static constexpr double kMinGapSeconds = 0.045;
    static constexpr double kLeadSeconds = 0.0015;

    void prepare(double sampleRate) {
        sampleRate_ = sampleRate;
        lowpassCoeff_ = coeff(1.0 / (2.0 * juce::MathConstants<double>::pi * 150.0));
        fastAttack_ = coeff(0.0005);
        fastRelease_ = coeff(0.010);
        slowCoeff_ = coeff(0.120);
        minGap_ = static_cast<std::int64_t>(kMinGapSeconds * sampleRate);
        lead_ = static_cast<std::int64_t>(kLeadSeconds * sampleRate);
        reset();
    }

    void reset() {
        lowpass_ = fast_ = slow_ = 0.0f;
        lastOnset_ = std::numeric_limits<std::int64_t>::min() / 2;
    }

    /** @brief Feeds one (mono) sample at @p position; true and @p onset set when a hit starts. */
    bool push(float sample, std::int64_t position, std::int64_t& onset) {
        lowpass_ += lowpassCoeff_ * (sample - lowpass_);
        const auto level = std::abs(sample - lowpass_);
        fast_ += (level > fast_ ? fastAttack_ : fastRelease_) * (level - fast_);
        slow_ += slowCoeff_ * (fast_ - slow_);
        if (position - lastOnset_ < minGap_ || fast_ < kThreshold || fast_ < kRatio * slow_)
            return false;
        lastOnset_ = position;
        onset = position - lead_;
        return true;
    }

  private:
    static constexpr float kThreshold = 0.01f;  // about -40 dBFS
    static constexpr float kRatio = 2.0f;

    float coeff(double seconds) const {
        return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * sampleRate_)));
    }

    double sampleRate_ = 44100.0;
    float lowpassCoeff_ = 0.0f, fastAttack_ = 0.0f, fastRelease_ = 0.0f, slowCoeff_ = 0.0f;
    float lowpass_ = 0.0f, fast_ = 0.0f, slow_ = 0.0f;
    std::int64_t minGap_ = 0, lead_ = 0, lastOnset_ = 0;
};

/**
 * @brief Beats warping: each hit plays at its own speed, starting where the warped timeline puts
 *        it, so drums stay sharp when the tempo changes (Live's Beats mode, "Loop Off").
 *
 * Slower than the file, a slice plays out and leaves a short gap before the next hit; faster, the
 * next hit cuts the slice short with a quick fade. Hits are found in the material as it streams
 * in (@ref OnsetDetector), so nothing needs analysing beforehand.
 *
 * A slice can only play material that has already arrived, so this reports @ref
 * kLatencySeconds of output latency, the same way Signalsmith does: the stream feeds what will
 * be heard that much later, and the voice lines the output up with unstretched tracks. That
 * window bounds the longest slice a slowdown plays in full.
 */
class BeatsClipStretcher final : public magda::engine::ClipStretcher {
  public:
    static constexpr double kLatencySeconds = 0.5;
    static constexpr double kFadeSeconds = 0.004;
    static constexpr double kMaxLagSeconds = 1.0;

    explicit BeatsClipStretcher(const magda::engine::StretchSetup& setup)
        : channels_(std::max(1, setup.numChannels)) {
        const auto cells =
            std::ceil(kLatencySeconds * setup.sampleRate / magda::engine::kStretchCellSamples);
        latency_ = static_cast<int>(cells) * magda::engine::kStretchCellSamples;
        fade_ = std::max(16, static_cast<int>(kFadeSeconds * setup.sampleRate));
        maxLag_ = static_cast<std::int64_t>(kMaxLagSeconds * setup.sampleRate);
        detector_.prepare(setup.sampleRate);

        const auto peak =
            std::clamp(std::max(setup.peakRate, setup.nominalRate), magda::engine::kMinStretchRate,
                       magda::engine::kMaxStretchRate);
        const auto needed = static_cast<std::int64_t>(std::ceil(latency_ * peak)) + maxLag_ +
                            magda::engine::stretchPushSamples() * 2 + fade_ * 4;
        capacity_ = 1;
        while (capacity_ < needed)
            capacity_ <<= 1;
        ring_.setSize(channels_, static_cast<int>(capacity_));
        allocatePreRoll(channels_, static_cast<int>(std::ceil(preRollSamples(peak) * 1.25)));
        reset();
    }

    int preRollSamples(double rate) const override {
        return static_cast<int>(std::ceil(latency_ * clampRate(rate)));
    }

    // The priming window opens at the audible sample, so the read-ahead is the whole window.
    int readAheadSamples(double rate) const override {
        return preRollSamples(rate);
    }

    int outputLatencySamples() const override {
        return latency_;
    }

    void reset() override {
        ring_.clear();
        detector_.reset();
        feedEnd_ = 0;
        outTime_ = 0;
        marks_.clear();
        onsets_.clear();
        current_ = {};
        fading_ = {};
    }

    std::int64_t prime(magda::engine::PrefetchStream& stream, std::int64_t until, int samples,
                       double rate) override {
        const auto before = readPreRoll(stream, until, samples);
        primeFromWindow(before.audio, rate);
        return before.missing;
    }

    bool canPrimeFromWindow() const override {
        return true;
    }

    bool primeFromWindow(juce::dsp::AudioBlock<const float> window, double) override {
        reset();
        const auto count = static_cast<int>(window.getNumSamples());
        append(window, count);
        // The window runs from the audible sample to what is heard one latency later.
        marks_.push({0, 0.0});
        marks_.push({latency_, static_cast<double>(count)});
        startGrain(0, false);
        return true;
    }

    void process(juce::dsp::AudioBlock<const float> input, double, double,
                 juce::dsp::AudioBlock<float> output) override {
        const auto out = static_cast<int>(output.getNumSamples());
        if (out <= 0)
            return;
        const auto in = static_cast<int>(input.getNumSamples());
        if (in > 0)
            append(input, in);
        marks_.push({outTime_ + latency_ + out, static_cast<double>(feedEnd_)});

        const auto outChannels = static_cast<int>(output.getNumChannels());
        for (int i = 0; i < out; ++i) {
            const auto heard = heardAt(outTime_ + i);
            advanceGrains(heard);
            for (int channel = 0; channel < outChannels; ++channel)
                output.setSample(channel, i, 0.0f);
            renderGrain(current_, output, i, outChannels);
            renderGrain(fading_, output, i, outChannels);
        }
        outTime_ += out;
    }

  private:
    static constexpr std::int64_t kOpenEnded = std::numeric_limits<std::int64_t>::max();

    /// A run of the file played at its own speed, from a hit to the next one.
    struct Grain {
        bool active = false;
        std::int64_t pos = 0;
        std::int64_t end = kOpenEnded;  ///< The next hit: the slice stops before playing it.
        float gain = 0.0f;
        float step = 0.0f;  ///< Per-sample gain change: up on entry, down when fading out.
    };

    /// A fixed-capacity FIFO, so nothing allocates on the audio thread.
    template <typename T, std::size_t N> class Fifo {
      public:
        void clear() {
            head_ = size_ = 0;
        }
        bool empty() const {
            return size_ == 0;
        }
        std::size_t size() const {
            return size_;
        }
        const T& at(std::size_t i) const {
            return items_[(head_ + i) % N];
        }
        const T& front() const {
            return at(0);
        }
        void pop() {
            head_ = (head_ + 1) % N;
            --size_;
        }
        void push(const T& item) {
            if (size_ == N)
                pop();  // Oldest first: the one furthest behind playback.
            items_[(head_ + size_) % N] = item;
            ++size_;
        }

      private:
        std::array<T, N> items_{};
        std::size_t head_ = 0, size_ = 0;
    };

    /// Output time against the reading heard then; interpolated between.
    struct Mark {
        std::int64_t out = 0;
        double source = 0.0;
    };

    static double clampRate(double rate) {
        return std::clamp(rate, magda::engine::kMinStretchRate, magda::engine::kMaxStretchRate);
    }

    void append(juce::dsp::AudioBlock<const float> block, int count) {
        const auto inChannels = static_cast<int>(block.getNumChannels());
        for (int i = 0; i < count; ++i) {
            const auto slot = static_cast<int>(feedEnd_ & (capacity_ - 1));
            float mono = 0.0f;
            for (int channel = 0; channel < channels_; ++channel) {
                const auto value =
                    inChannels > 0 ? block.getSample(std::min(channel, inChannels - 1), i) : 0.0f;
                ring_.setSample(channel, slot, value);
                mono += value;
            }
            std::int64_t onset = 0;
            if (detector_.push(mono / static_cast<float>(channels_), feedEnd_, onset))
                onsets_.push(std::max<std::int64_t>(onset, 0));
            ++feedEnd_;
        }
    }

    double heardAt(std::int64_t time) {
        while (marks_.size() > 2 && marks_.at(1).out <= time)
            marks_.pop();
        if (marks_.size() < 2)
            return marks_.empty() ? 0.0 : marks_.front().source;
        const auto& a = marks_.at(0);
        const auto& b = marks_.at(1);
        if (b.out <= a.out)
            return b.source;
        const auto t = static_cast<double>(time - a.out) / static_cast<double>(b.out - a.out);
        return a.source + (b.source - a.source) * std::clamp(t, 0.0, 1.0);
    }

    void startGrain(std::int64_t at, bool fadeIn) {
        if (current_.active) {
            fading_ = current_;
            fading_.step = -fading_.gain / static_cast<float>(fade_);
        }
        current_ = {};
        current_.active = true;
        current_.pos = at;
        // A short ramp in, unless the grain opens the clip: the first hit keeps its full attack.
        current_.gain = fadeIn ? 0.0f : 1.0f;
        current_.step = fadeIn ? 1.0f / 16.0f : 0.0f;
        while (!onsets_.empty() && onsets_.front() <= at)
            onsets_.pop();
        current_.end = onsets_.empty() ? kOpenEnded : onsets_.front();
    }

    void advanceGrains(double heard) {
        const auto playhead = static_cast<std::int64_t>(std::floor(heard));
        if (!onsets_.empty() && playhead >= onsets_.front()) {
            startGrain(playhead, true);
        } else if (current_.active && current_.end == kOpenEnded && !onsets_.empty()) {
            current_.end = onsets_.front();
        }
        // Faster than the file with no hit for a long time: catch up rather than fall behind.
        if (current_.active && playhead - current_.pos > maxLag_)
            startGrain(playhead, true);
    }

    void renderGrain(Grain& grain, juce::dsp::AudioBlock<float>& output, int index,
                     int outChannels) {
        if (!grain.active)
            return;
        // The material isn't here yet, or is already gone from the ring: nothing to play.
        if (grain.pos >= feedEnd_ || feedEnd_ - grain.pos >= capacity_) {
            grain.active = false;
            return;
        }
        // Stop short of the next hit, and of the end of what has arrived, with a fade.
        const auto stopAt = std::min(grain.end, feedEnd_);
        if (grain.step >= 0.0f && grain.pos >= stopAt - fade_)
            grain.step = -std::max(grain.gain, 1.0e-3f) / static_cast<float>(fade_);

        grain.gain = std::clamp(grain.gain + grain.step, 0.0f, 1.0f);
        if (grain.step > 0.0f && grain.gain >= 1.0f)
            grain.step = 0.0f;

        const auto slot = static_cast<int>(grain.pos & (capacity_ - 1));
        for (int channel = 0; channel < outChannels; ++channel)
            output.addSample(channel, index,
                             ring_.getSample(std::min(channel, channels_ - 1), slot) * grain.gain);
        ++grain.pos;
        if (grain.step < 0.0f && grain.gain <= 0.0f)
            grain.active = false;
    }

    int channels_ = 2;
    int latency_ = 0;
    int fade_ = 0;
    std::int64_t maxLag_ = 0;
    std::int64_t capacity_ = 1;
    juce::AudioBuffer<float> ring_;
    OnsetDetector detector_;
    std::int64_t feedEnd_ = 0;
    std::int64_t outTime_ = 0;
    Fifo<Mark, 1024> marks_;
    Fifo<std::int64_t, 512> onsets_;
    Grain current_;
    Grain fading_;
};

}  // namespace disableton
