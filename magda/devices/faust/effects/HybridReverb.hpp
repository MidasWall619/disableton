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
 * @brief One uniformly partitioned overlap-save stage of a convolver.
 *
 * It collects input in blocks of block(); at the end of each block it convolves the block with
 * the partitions it is given and hands back block() samples of output. A stage that covers the
 * impulse response from tap block() onwards is never late, because those samples are due from
 * the next block on.
 */
class ConvolutionStage {
  public:
    /// Allocates for blocks of @p block samples and up to @p maxPartitions partitions.
    void prepare(int block, int maxPartitions);
    void reset();
    int block() const {
        return block_;
    }
    int spectrumValues() const {
        return 2 * block_ + 2;
    }
    /**
     * @brief Takes one input sample. At the end of a block, convolves it with @p partitions
     *        spectra from @p spectra and returns the block's output; otherwise returns null.
     */
    const float* push(float input, const float* spectra, int partitions);

  private:
    int block_ = 0;
    int maxPartitions_ = 0;
    int filled_ = 0;
    int fdlHead_ = 0;
    sdk::RealFft fft_;
    std::vector<float> frame_;  // previous block, current block
    std::vector<float> fdl_;    // frequency-domain delay line: maxPartitions spectra
    std::vector<float> accumulator_;
    std::vector<float> timeOut_;
};

/**
 * @brief Zero-latency partitioned convolution of one channel.
 *
 * Three parts share the impulse response. The first kHead taps run directly in time. The taps up
 * to kLargeBlock run as kSmallPartitions partitions of kSmallBlock in the frequency domain, and
 * the rest as partitions of kLargeBlock. Each stage starts at its own block size, so the output is
 * never late, and the long tail costs few large transforms instead of hundreds of small ones.
 * The impulse responses are set as precomputed partition spectra, so switching between them on the
 * audio thread costs nothing.
 */
class PartitionedConvolver {
  public:
    static constexpr int kHead = 256;
    static constexpr int kSmallBlock = 256;
    static constexpr int kLargeBlock = 2048;
    static constexpr int kSmallPartitions = (kLargeBlock - kSmallBlock) / kSmallBlock;
    static constexpr int kSmallSpectrum = 2 * kSmallBlock + 2;
    static constexpr int kLargeSpectrum = 2 * kLargeBlock + 2;

    /// An impulse response ready to convolve: its head taps and its partitions' spectra.
    struct Kernel {
        std::array<float, kHead> head{};  // reversed: head[kHead - 1] is tap 0
        int smallPartitions = 0;
        std::vector<float> small;  // smallPartitions * kSmallSpectrum
        int largePartitions = 0;
        std::vector<float> large;  // largePartitions * kLargeSpectrum
    };

    /// Prepares @p ir into @p kernel. Allocates.
    static void makeKernel(const std::vector<float>& ir, Kernel& kernel);

    /// Allocates room for kernels of up to @p maxLargePartitions large partitions.
    void prepare(int maxLargePartitions);
    void reset();
    /// The kernel to convolve with, or null for silence. Not owned.
    void setKernel(const Kernel* kernel) {
        kernel_ = kernel;
    }
    float process(float input);

  private:
    static constexpr int kRing = 2 * kLargeBlock;  // a power of two above kLargeBlock

    void addToRing(const float* block, int count);

    const Kernel* kernel_ = nullptr;
    // Twice kHead of input history, written twice so the head's dot product is contiguous.
    std::array<float, 2 * kHead> history_{};
    int historyPos_ = 0;
    ConvolutionStage small_;
    ConvolutionStage large_;
    std::array<float, kRing> ring_{};  // output due from the stages, by sample
    int ringPos_ = 0;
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
        double lfoSin = 0.0;  // the LFO as a unit vector, rotated each sample
        double lfoCos = 1.0;
        double stepSin = 0.0;
        double stepCos = 1.0;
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
