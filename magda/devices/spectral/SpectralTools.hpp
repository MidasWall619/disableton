// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: spectral devices of our own: Freeze and Vocoder. JUCE-free.

#pragma once

#include <array>
#include <atomic>
#include <magda/sdk/device/Device.hpp>
#include <magda/sdk/dsp/Random.hpp>
#include <string>
#include <vector>

#include "devices/spectral/Stft.hpp"

namespace magda::devices::spectral {

/// The controls every spectral tool keeps: descriptors, normalized values, real values.
class SpectralTool : public sdk::Device {
  public:
    SpectralTool(std::string pluginId, std::string name,
                 std::vector<sdk::ParameterDescriptor> params);

    int parameterCount() const override {
        return static_cast<int>(descriptors_.size());
    }
    sdk::ParameterDescriptor parameterDescriptor(int slot) const override;
    float parameterValue(int slot) const override;
    void setParameterValue(int slot, float normalized) override;

    float real(int slot) const;
    int choice(int slot) const;

  protected:
    std::string pluginId_;
    std::string name_;

  private:
    std::vector<sdk::ParameterDescriptor> descriptors_;
    std::vector<sdk::ParameterDomain> domains_;
    std::vector<std::atomic<float>> values_;
};

/**
 * @brief Holds the sound's spectrum and lets it ring on, or smears it over time.
 *
 * Freeze keeps the last frame's magnitudes and gives each new frame fresh phases, so a held
 * chord sustains as a pad. Blur lets each bin's level follow the sound slowly instead.
 */
class Freeze final : public SpectralTool {
  public:
    static constexpr const char* xmlTypeName = "magda_freeze";
    enum Slot { kFreeze, kBlur, kMix, kOutput, kSlotCount };
    static constexpr int kMaxChannels = 2;

    Freeze();

    sdk::DeviceProperties properties() const override;
    void prepare(const sdk::PrepareContext& context) override;
    void reset() override;
    void process(sdk::ProcessContext& context) override;
    int latencySamples() const override {
        return stft_.latencySamples();
    }
    std::int64_t tailSamples() const override {
        return static_cast<std::int64_t>(sampleRate_ * 4.0);
    }

  private:
    void processFrame(int channel, float* spectrum, bool frozen, float blur);

    Stft stft_;
    double sampleRate_ = 48000.0;
    std::array<std::vector<float>, kMaxChannels> held_;  // magnitudes, per channel
    std::vector<float> dry_;
    sdk::Xoshiro256 random_{0xF2EE2E};
    float wetGain_ = 1.0f, dryGain_ = 0.0f;
};

/**
 * @brief Makes one sound speak with the shape of another.
 *
 * The input is the voice (the modulator); its spectrum, in Bands from Low to High, shapes the
 * carrier: a sidechain, noise, or a bright buzz at Pitch. Formant moves the voice's shape up or
 * down; Attack and Release set how fast the bands follow it; Unvoiced adds noise so consonants
 * still come through.
 */
class Vocoder final : public SpectralTool {
  public:
    static constexpr const char* xmlTypeName = "magda_vocoder";
    enum Slot {
        kCarrier,
        kPitch,
        kBands,
        kLow,
        kHigh,
        kFormant,
        kAttack,
        kRelease,
        kUnvoiced,
        kMix,
        kOutput,
        kSlotCount
    };
    enum class Carrier { Sidechain, Noise, Buzz };
    static constexpr int kMaxChannels = 2;
    static constexpr int kMaxBands = 40;

    Vocoder();

    sdk::DeviceProperties properties() const override;
    void prepare(const sdk::PrepareContext& context) override;
    void reset() override;
    void process(sdk::ProcessContext& context) override;
    int latencySamples() const override {
        return voice_.latencySamples();
    }

  private:
    void layoutBands(int bands, float lowHz, float highHz);
    void processFrame(int channel, float* spectrum);

    Stft voice_;
    Stft carrier_;
    double sampleRate_ = 48000.0;
    std::array<std::vector<float>, kMaxChannels> carrierSpectrum_;
    std::array<std::array<float, kMaxBands>, kMaxChannels> envelope_{};
    std::vector<int> bandOfBin_;  // -1 outside Low..High
    int bandCount_ = 0;
    float laidLow_ = 0.0f, laidHigh_ = 0.0f;
    std::array<float, kMaxBands> voiceBand_{}, carrierBand_{};
    std::array<double, kMaxChannels> buzzPhase_{};
    sdk::Xoshiro256 random_{0x70C0DE};
    std::vector<float> carrierScratch_, carrierOut_, dry_;
    float attackCoef_ = 0.5f, releaseCoef_ = 0.1f, formantRatio_ = 1.0f;
    float wetGain_ = 1.0f, dryGain_ = 0.0f;
};

}  // namespace magda::devices::spectral
