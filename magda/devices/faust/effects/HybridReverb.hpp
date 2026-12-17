// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a hybrid reverb of our own: a convolution stage and an algorithmic stage, in series
// or in parallel. Native, no Faust engine.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <magda/sdk/dsp/Fft.hpp>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"

namespace magda::devices::faust {

/**
 * @brief Zero-latency partitioned convolution of one channel.
 *
 * The first kBlock taps run directly in time; the rest run as uniform partitions of kBlock in
 * the frequency domain (overlap-save), computed at the end of each block for the next, so the
 * output is never late. The impulse responses are set as precomputed partition spectra, so
 * switching between them on the audio thread costs nothing.
 */
class PartitionedConvolver {
  public:
    static constexpr int kBlock = 256;
    static constexpr int kFftSize = 2 * kBlock;
    static constexpr int kSpectrumValues = kFftSize + 2;

    /// An impulse response ready to convolve: its head taps and its partitions' spectra.
    struct Kernel {
        std::array<float, kBlock> head{};
        int partitions = 0;          // after the head
        std::vector<float> spectra;  // partitions * kSpectrumValues
    };

    /// Prepares @p ir into @p kernel with @p fft (sized kFftSize). Allocates.
    static void makeKernel(const std::vector<float>& ir, sdk::RealFft& fft, Kernel& kernel);

    /// Allocates room for kernels of up to @p maxPartitions partitions.
    void prepare(int maxPartitions);
    void reset();
    /// The kernel to convolve with, or null for silence. Not owned.
    void setKernel(const Kernel* kernel) {
        kernel_ = kernel;
    }
    float process(float input);

  private:
    void endOfBlock();

    const Kernel* kernel_ = nullptr;
    sdk::RealFft fft_;
    // Twice kBlock of input history, written twice so the head's dot product is contiguous.
    std::array<float, 2 * kBlock> history_{};
    int historyPos_ = 0;
    std::array<float, kFftSize> frame_{};  // previous block, current block
    int filled_ = 0;
    std::vector<float> fdl_;  // frequency-domain delay line: maxPartitions spectra
    int fdlHead_ = 0;
    int maxPartitions_ = 0;
    std::array<float, kSpectrumValues> accumulator_{};
    std::array<float, kFftSize> timeOut_{};
    std::array<float, kBlock> tail_{};
};

/**
 * @brief Eight-line feedback delay network with input diffusion, damping, modulated lines and
 *        freeze.
 */
class FdnReverb {
  public:
    static constexpr int kLines = 8;

    struct Settings {
        float size = 0.5f;  // 0..1
        float decaySeconds = 2.0f;
        float diffusion = 0.7f;   // 0..1
        float damping = 0.3f;     // 0..1
        float modulation = 0.3f;  // 0..1
        bool freeze = false;
    };

    void prepare(double sampleRate);
    void reset();
    void process(float inL, float inR, float& outL, float& outR, const Settings& settings);
    /// Call once per block, before process(), with the block's settings.
    void update(const Settings& settings);

  private:
    struct Line {
        std::vector<float> buffer;
        int mask = 0;
        int write = 0;
        float delay = 1.0f;  // samples, smoothed towards target
        float target = 1.0f;
        float gain = 0.0f;
        float lowpass = 0.0f;
        double phase = 0.0;
        double phaseStep = 0.0;
    };
    struct Allpass {
        std::vector<float> buffer;
        int length = 1;
        int pos = 0;
    };

    static float allpass(Allpass& ap, float input, float gain);

    double sampleRate_ = 48000.0;
    std::array<Line, kLines> lines_;
    std::array<std::array<Allpass, 4>, 2> diffusers_;
    float diffusionGain_ = 0.0f;
    float dampCoef_ = 0.0f;
    float modDepth_ = 0.0f;
    bool frozen_ = false;
};

class HybridReverb : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_hybrid_reverb";

    HybridReverb();

    static constexpr int kRoutingSlot = 0;
    static constexpr int kBlendSlot = 1;
    static constexpr int kSpaceSlot = 2;
    static constexpr int kPredelaySlot = 3;
    static constexpr int kSizeSlot = 4;
    static constexpr int kDecaySlot = 5;
    static constexpr int kDiffusionSlot = 6;
    static constexpr int kDampingSlot = 7;
    static constexpr int kModulationSlot = 8;
    static constexpr int kFreezeSlot = 9;
    static constexpr int kLowCutSlot = 10;
    static constexpr int kHighCutSlot = 11;
    static constexpr int kWidthSlot = 12;
    static constexpr int kDuckingSlot = 13;
    static constexpr int kMixSlot = 14;
    static constexpr int kOutputSlot = 15;
    static constexpr int kHostSlotCount = 16;

    enum class Routing { Serial, Parallel, Algorithm, Convolution };

    /// The built-in spaces: impulse responses Disableton synthesises, not recordings.
    struct Space {
        const char* name;
        float seconds;        // length of the response
        float lowT60;         // decay of the lows, s
        float highT60;        // decay of the highs, s
        float earlyMs;        // when the first reflection arrives
        float earlyWindowMs;  // over how long the early reflections spread
        int earlyCount;
        float brightness;  // 0..1, the tail's top end
        float echoMs;      // > 0: a repeating flutter (spring, tunnel)
    };
    static const std::vector<Space>& spaces();
    /// The response of @p space for @p channel (0 or 1) at @p sampleRate, energy-normalised.
    static std::vector<float> synthesiseSpace(const Space& space, int channel, double sampleRate);

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Hybrid Reverb";
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_hybrid_reverb_";
    }
    bool producesAudioWithoutInput() const override {
        return true;
    }
    double tailSeconds() const override {
        return 30.0;
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;
    float real(int slot) const;

    double preparedRate_ = 0.0;
    std::vector<std::array<PartitionedConvolver::Kernel, 2>> kernels_;
    std::array<PartitionedConvolver, 2> convolvers_;
    FdnReverb fdn_;

    std::vector<float> predelay_;  // two channels, interleaved
    int predelayMask_ = 0;
    int predelayWrite_ = 0;

    // Two-pole TPT filters on the wet input: high-pass then low-pass, per channel.
    std::array<float, 2> hpS1_{}, hpS2_{}, lpS1_{}, lpS2_{};

    float duckEnvelope_ = 0.0f;
    // Smoothed gains.
    float convGain_ = 0.0f, algoGain_ = 1.0f, dryGain_ = 1.0f, wetGain_ = 0.0f, width_ = 1.0f;
    float outputGain_ = 1.0f;
    bool primed_ = false;
};

}  // namespace magda::devices::faust
