// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/faust/effects/HybridReverb.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numeric>

namespace magda::devices::faust {

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kLn1000 = 6.90775527898f;  // a T60 is a fall of 60 dB: ln(1000)

float dbToGain(float db) {
    return std::pow(10.0f, db / 20.0f);
}

float smoothingCoef(double seconds, double sampleRate) {
    return 1.0f - static_cast<float>(std::exp(-1.0 / (seconds * sampleRate)));
}

int nextPowerOfTwo(int value) {
    return static_cast<int>(std::bit_ceil(static_cast<unsigned>(std::max(value, 1))));
}

struct XorShift {
    std::uint32_t state;
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state & 0xffffff) / static_cast<float>(0x7fffff) - 1.0f;
    }
};

std::uint32_t seedOf(const char* name, int channel) {
    std::uint32_t hash = 2166136261u;
    for (const char* c = name; *c != '\0'; ++c)
        hash = (hash ^ static_cast<unsigned char>(*c)) * 16777619u;
    return (hash ^ static_cast<std::uint32_t>(channel * 0x9e3779b9u)) | 1u;
}

// A two-pole TPT state-variable section: returns the high-pass or the low-pass output.
float svfHighPass(float x, float g, float k, float& s1, float& s2) {
    const float hp = (x - (g + k) * s1 - s2) / (1.0f + g * (g + k));
    const float bp = g * hp + s1;
    const float lp = g * bp + s2;
    s1 = g * hp + bp;
    s2 = g * bp + lp;
    return hp;
}

float svfLowPass(float x, float g, float k, float& s1, float& s2) {
    const float hp = (x - (g + k) * s1 - s2) / (1.0f + g * (g + k));
    const float bp = g * hp + s1;
    const float lp = g * bp + s2;
    s1 = g * hp + bp;
    s2 = g * bp + lp;
    return lp;
}

float flushDenormal(float x) {
    return std::abs(x) < 1.0e-15f ? 0.0f : x;
}

}  // namespace

// ---- ConvolutionStage ---------------------------------------------------------------------

void ConvolutionStage::prepare(int block, int maxPartitions) {
    block_ = block;
    maxPartitions_ = std::max(1, maxPartitions);
    fft_.prepare(2 * block_);
    frame_.assign(static_cast<size_t>(2 * block_), 0.0f);
    fdl_.assign(static_cast<size_t>(maxPartitions_ * spectrumValues()), 0.0f);
    accumulator_.assign(static_cast<size_t>(spectrumValues()), 0.0f);
    timeOut_.assign(static_cast<size_t>(2 * block_), 0.0f);
    reset();
}

void ConvolutionStage::reset() {
    std::fill(frame_.begin(), frame_.end(), 0.0f);
    std::fill(fdl_.begin(), fdl_.end(), 0.0f);
    filled_ = 0;
    fdlHead_ = 0;
}

const float* ConvolutionStage::push(float input, const float* spectra, int partitions) {
    if (block_ == 0)
        return nullptr;
    frame_[static_cast<size_t>(block_ + filled_)] = input;
    if (++filled_ < block_)
        return nullptr;
    filled_ = 0;

    // The newest block's spectrum joins the delay line, so a kernel switch finds it full.
    const int values = spectrumValues();
    fdlHead_ = (fdlHead_ + 1) % maxPartitions_;
    fft_.forward(frame_.data(), fdl_.data() + static_cast<size_t>(fdlHead_ * values));
    std::copy_n(frame_.begin() + block_, block_, frame_.begin());

    partitions = std::min(partitions, maxPartitions_);
    if (spectra == nullptr || partitions <= 0)
        return nullptr;

    std::fill(accumulator_.begin(), accumulator_.end(), 0.0f);
    float* acc = accumulator_.data();
    for (int p = 0; p < partitions; ++p) {
        const int slot = (fdlHead_ - p + maxPartitions_) % maxPartitions_;
        const float* x = fdl_.data() + static_cast<size_t>(slot * values);
        const float* h = spectra + static_cast<size_t>(p * values);
        for (int i = 0; i < values; i += 2) {
            acc[i] += x[i] * h[i] - x[i + 1] * h[i + 1];
            acc[i + 1] += x[i] * h[i + 1] + x[i + 1] * h[i];
        }
    }
    fft_.inverse(acc, timeOut_.data());
    return timeOut_.data() + block_;
}

// ---- PartitionedConvolver -----------------------------------------------------------------

namespace {

/// The spectra of @p count partitions of @p block taps of @p ir, from tap @p first on.
std::vector<float> partitionSpectra(const std::vector<float>& ir, size_t first, int block,
                                    int count) {
    const int values = 2 * block + 2;
    std::vector<float> spectra(static_cast<size_t>(count * values), 0.0f);
    if (count <= 0)
        return spectra;
    sdk::RealFft fft;
    fft.prepare(2 * block);
    std::vector<float> segment(static_cast<size_t>(2 * block), 0.0f);
    for (int p = 0; p < count; ++p) {
        std::fill(segment.begin(), segment.end(), 0.0f);
        const size_t start = first + static_cast<size_t>(p * block);
        if (start < ir.size()) {
            const size_t n = std::min<size_t>(static_cast<size_t>(block), ir.size() - start);
            std::copy_n(ir.begin() + static_cast<std::ptrdiff_t>(start), n, segment.begin());
        }
        fft.forward(segment.data(), spectra.data() + static_cast<size_t>(p * values));
    }
    return spectra;
}

}  // namespace

void PartitionedConvolver::makeKernel(const std::vector<float>& ir, Kernel& kernel) {
    kernel.head.fill(0.0f);
    const int headTaps = static_cast<int>(std::min<size_t>(ir.size(), kHead));
    for (int t = 0; t < headTaps; ++t)
        kernel.head[static_cast<size_t>(kHead - 1 - t)] = ir[static_cast<size_t>(t)];

    const auto partitionsFrom = [&ir](size_t first, int block) {
        return ir.size() > first
                   ? static_cast<int>((ir.size() - first + static_cast<size_t>(block) - 1) /
                                      static_cast<size_t>(block))
                   : 0;
    };
    kernel.smallPartitions = std::min(kSmallPartitions, partitionsFrom(kHead, kSmallBlock));
    kernel.small = partitionSpectra(ir, kHead, kSmallBlock, kernel.smallPartitions);
    kernel.largePartitions = partitionsFrom(kLargeBlock, kLargeBlock);
    kernel.large = partitionSpectra(ir, kLargeBlock, kLargeBlock, kernel.largePartitions);
}

void PartitionedConvolver::prepare(int maxLargePartitions) {
    small_.prepare(kSmallBlock, kSmallPartitions);
    large_.prepare(kLargeBlock, maxLargePartitions);
    reset();
}

void PartitionedConvolver::reset() {
    history_.fill(0.0f);
    historyPos_ = 0;
    small_.reset();
    large_.reset();
    ring_.fill(0.0f);
    ringPos_ = 0;
}

void PartitionedConvolver::addToRing(const float* block, int count) {
    // Due from the next sample on.
    for (int i = 0; i < count; ++i)
        ring_[static_cast<size_t>((ringPos_ + 1 + i) & (kRing - 1))] += block[i];
}

float PartitionedConvolver::process(float input) {
    history_[static_cast<size_t>(historyPos_)] = input;
    history_[static_cast<size_t>(historyPos_ + kHead)] = input;

    float out = 0.0f;
    if (kernel_ != nullptr) {
        // Oldest of the window at historyPos_ + 1, newest at historyPos_ + kHead; the head is
        // stored reversed to match. Eight sums let the compiler use vector registers.
        const float* window = history_.data() + historyPos_ + 1;
        const float* head = kernel_->head.data();
        std::array<float, 8> sums{};
        for (int t = 0; t < kHead; t += 8)
            for (int j = 0; j < 8; ++j)
                sums[static_cast<size_t>(j)] += head[t + j] * window[t + j];
        out = ((sums[0] + sums[1]) + (sums[2] + sums[3])) +
              ((sums[4] + sums[5]) + (sums[6] + sums[7]));
    }
    historyPos_ = (historyPos_ + 1) % kHead;

    auto& due = ring_[static_cast<size_t>(ringPos_)];
    if (kernel_ != nullptr)
        out += due;
    due = 0.0f;

    const float* smallSpectra = kernel_ != nullptr ? kernel_->small.data() : nullptr;
    const float* largeSpectra = kernel_ != nullptr ? kernel_->large.data() : nullptr;
    if (const auto* block =
            small_.push(input, smallSpectra, kernel_ != nullptr ? kernel_->smallPartitions : 0))
        addToRing(block, kSmallBlock);
    if (const auto* block =
            large_.push(input, largeSpectra, kernel_ != nullptr ? kernel_->largePartitions : 0))
        addToRing(block, kLargeBlock);

    ringPos_ = (ringPos_ + 1) & (kRing - 1);
    return out;
}

// ---- FdnReverb ----------------------------------------------------------------------------

namespace {
constexpr std::array<float, FdnReverb::kLines> kLineMs{31.7f, 37.1f, 41.9f, 46.3f,
                                                       53.3f, 59.9f, 67.1f, 73.7f};
constexpr std::array<float, FdnReverb::kLines> kLfoHz{0.31f, 0.43f, 0.57f, 0.67f,
                                                      0.79f, 0.89f, 1.03f, 1.13f};
constexpr std::array<std::array<float, 4>, 2> kDiffuserMs{
    {{4.77f, 3.59f, 12.73f, 9.31f}, {4.91f, 3.71f, 12.37f, 9.59f}}};
constexpr float kMaxSizeScale = 2.0f;
constexpr float kMaxModMs = 1.2f;
}  // namespace

void FdnReverb::prepare(double sampleRate) {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    const int longest = static_cast<int>(
        std::ceil((kLineMs.back() * kMaxSizeScale + kMaxModMs + 2.0f) * 0.001 * sampleRate_));
    for (int i = 0; i < kLines; ++i) {
        auto& line = lines_[static_cast<size_t>(i)];
        const int size = nextPowerOfTwo(longest + 4);
        line.buffer.assign(static_cast<size_t>(size), 0.0f);
        line.mask = size - 1;
        const double step = 2.0 * 3.141592653589793 * kLfoHz[static_cast<size_t>(i)] / sampleRate_;
        line.stepCos = std::cos(step);
        line.stepSin = std::sin(step);
        line.lfoSin = std::sin(0.7 * i);
        line.lfoCos = std::cos(0.7 * i);
    }
    for (int c = 0; c < 2; ++c)
        for (int a = 0; a < 4; ++a) {
            auto& ap = diffusers_[static_cast<size_t>(c)][static_cast<size_t>(a)];
            ap.length = std::max(
                1, static_cast<int>(kDiffuserMs[static_cast<size_t>(c)][static_cast<size_t>(a)] *
                                    0.001 * sampleRate_));
            ap.buffer.assign(static_cast<size_t>(ap.length), 0.0f);
        }
    reset();
    update(Settings{});
    for (auto& line : lines_)
        line.delay = line.target;
}

void FdnReverb::reset() {
    for (auto& line : lines_) {
        std::fill(line.buffer.begin(), line.buffer.end(), 0.0f);
        line.write = 0;
        line.lowpass = 0.0f;
    }
    for (auto& channel : diffusers_)
        for (auto& ap : channel) {
            std::fill(ap.buffer.begin(), ap.buffer.end(), 0.0f);
            ap.pos = 0;
        }
}

void FdnReverb::update(const Settings& s) {
    const float scale = 0.35f + (kMaxSizeScale - 0.35f) * std::clamp(s.size, 0.0f, 1.0f);
    frozen_ = s.freeze;
    const float t60 = std::max(0.05f, s.decaySeconds);
    for (int i = 0; i < kLines; ++i) {
        auto& line = lines_[static_cast<size_t>(i)];
        line.target =
            kLineMs[static_cast<size_t>(i)] * scale * 0.001f * static_cast<float>(sampleRate_);
        line.gain =
            frozen_ ? 1.0f
                    : std::exp(-kLn1000 * line.target / (t60 * static_cast<float>(sampleRate_)));
    }
    diffusionGain_ = 0.75f * std::clamp(s.diffusion, 0.0f, 1.0f);
    dampCoef_ = frozen_ ? 0.0f : 0.7f * std::clamp(s.damping, 0.0f, 1.0f);
    modDepth_ =
        std::clamp(s.modulation, 0.0f, 1.0f) * kMaxModMs * 0.001f * static_cast<float>(sampleRate_);
}

float FdnReverb::allpass(Allpass& ap, float input, float gain) {
    const float delayed = ap.buffer[static_cast<size_t>(ap.pos)];
    const float v = input + gain * delayed;
    ap.buffer[static_cast<size_t>(ap.pos)] = flushDenormal(v);
    ap.pos = (ap.pos + 1) % ap.length;
    return delayed - gain * v;
}

void FdnReverb::process(float inL, float inR, float& outL, float& outR, const Settings&) {
    if (frozen_)
        inL = inR = 0.0f;
    for (auto& ap : diffusers_[0])
        inL = allpass(ap, inL, diffusionGain_);
    for (auto& ap : diffusers_[1])
        inR = allpass(ap, inR, diffusionGain_);

    std::array<float, kLines> read{};
    std::array<float, kLines> fed{};
    float sum = 0.0f;
    for (int i = 0; i < kLines; ++i) {
        auto& line = lines_[static_cast<size_t>(i)];
        line.delay += (line.target - line.delay) * 0.0005f;
        const float delay = std::max(1.0f, line.delay + modDepth_ * static_cast<float>(line.lfoSin));
        // The LFO turns by a fixed rotation each sample instead of calling sin().
        const double sinNext = line.lfoSin * line.stepCos + line.lfoCos * line.stepSin;
        line.lfoCos = line.lfoCos * line.stepCos - line.lfoSin * line.stepSin;
        line.lfoSin = sinNext;
        const float position = static_cast<float>(line.write) - delay;
        const float floorPos = std::floor(position);
        const float frac = position - floorPos;
        const int index = static_cast<int>(floorPos);
        const float a = line.buffer[static_cast<size_t>(index & line.mask)];
        const float b = line.buffer[static_cast<size_t>((index + 1) & line.mask)];
        const float value = a + (b - a) * frac;
        read[static_cast<size_t>(i)] = value;
        line.lowpass = flushDenormal(value + (line.lowpass - value) * dampCoef_);
        fed[static_cast<size_t>(i)] = line.lowpass * line.gain;
        sum += fed[static_cast<size_t>(i)];
    }

    const float householder = sum * (2.0f / kLines);
    for (int i = 0; i < kLines; ++i) {
        auto& line = lines_[static_cast<size_t>(i)];
        const float input = (i % 2 == 0 ? inL : inR) * 0.5f;
        line.buffer[static_cast<size_t>(line.write)] =
            flushDenormal(fed[static_cast<size_t>(i)] - householder + input);
        line.write = (line.write + 1) & line.mask;
    }

    // 0.8 sets the network level with the convolution stage, so Blend crossfades evenly.
    outL = 0.8f * (read[0] - read[2] + read[4] - read[6]);
    outR = 0.8f * (read[1] - read[3] + read[5] - read[7]);
}

// ---- Spaces -------------------------------------------------------------------------------

const std::vector<HybridReverb::Space>& HybridReverb::spaces() {
    static const std::vector<Space> kSpaces{
        {"Small Room", 0.6f, 0.5f, 0.3f, 3.0f, 25.0f, 18, 0.5f, 0.0f},
        {"Studio", 0.9f, 0.8f, 0.5f, 5.0f, 35.0f, 22, 0.6f, 0.0f},
        {"Chamber", 1.6f, 1.5f, 1.0f, 8.0f, 50.0f, 26, 0.65f, 0.0f},
        {"Concert Hall", 2.0f, 2.6f, 1.6f, 18.0f, 80.0f, 30, 0.55f, 0.0f},
        {"Cathedral", 2.0f, 4.5f, 2.5f, 30.0f, 120.0f, 34, 0.45f, 0.0f},
        {"Cave", 2.0f, 3.2f, 1.2f, 40.0f, 150.0f, 20, 0.3f, 0.0f},
        {"Plate", 2.0f, 2.2f, 1.8f, 0.5f, 5.0f, 40, 0.9f, 0.0f},
        {"Spring", 1.8f, 1.8f, 1.0f, 2.0f, 10.0f, 8, 0.6f, 33.0f},
        {"Tunnel", 2.0f, 2.8f, 1.4f, 12.0f, 60.0f, 16, 0.5f, 70.0f},
    };
    return kSpaces;
}

std::vector<float> HybridReverb::synthesiseSpace(const Space& space, int channel,
                                                 double sampleRate) {
    const auto rate = static_cast<float>(sampleRate);
    const int length =
        std::max(PartitionedConvolver::kHead, static_cast<int>(space.seconds * rate));
    std::vector<float> ir(static_cast<size_t>(length), 0.0f);
    XorShift random{seedOf(space.name, channel)};

    // The tail: noise split at 700 Hz, each band falling at its own T60, the top rolled off by
    // brightness, building up over the early window.
    const float lowCoef = 1.0f - std::exp(-2.0f * kPi * 700.0f / rate);
    const float topHz = std::min(2000.0f + space.brightness * 16000.0f, rate * 0.45f);
    const float topCoef = 1.0f - std::exp(-2.0f * kPi * topHz / rate);
    const float tailStart = space.earlyMs * 0.001f;
    const float buildUp = std::max(0.002f, space.earlyWindowMs * 0.001f);
    float low = 0.0f, top = 0.0f;
    for (int n = 0; n < length; ++n) {
        const float t = static_cast<float>(n) / rate;
        const float noise = random.next();
        low += (noise - low) * lowCoef;
        top += ((noise - low) - top) * topCoef;
        if (t < tailStart)
            continue;
        const float since = t - tailStart;
        const float density = std::min(1.0f, since / buildUp);
        ir[static_cast<size_t>(n)] = (low * std::exp(-kLn1000 * t / space.lowT60) * 2.0f +
                                      top * std::exp(-kLn1000 * t / space.highT60)) *
                                     density * density;
    }

    // Early reflections: single taps, thinning and falling across the early window.
    float tailEnergy = 0.0f;
    for (float v : ir)
        tailEnergy += v * v;
    std::vector<float> early(ir.size(), 0.0f);
    float earlyEnergy = 0.0f;
    for (int k = 0; k < space.earlyCount; ++k) {
        const float position =
            static_cast<float>(k) / static_cast<float>(std::max(1, space.earlyCount));
        const float jitter = 0.5f + 0.5f * (random.next() * 0.5f + 0.5f);
        const float ms = space.earlyMs + space.earlyWindowMs * std::pow(position, 1.5f) * jitter;
        const int n = static_cast<int>(ms * 0.001f * rate);
        if (n < 0 || n >= length)
            continue;
        const float amp = (1.0f - 0.6f * position) * (random.next() < 0.0f ? -1.0f : 1.0f);
        early[static_cast<size_t>(n)] += amp;
        earlyEnergy += amp * amp;
    }
    // Early reflections carry about a quarter of the energy.
    const float earlyScale =
        earlyEnergy > 0.0f ? std::sqrt(0.33f * tailEnergy / earlyEnergy) : 0.0f;
    for (size_t n = 0; n < ir.size(); ++n)
        ir[n] += early[n] * earlyScale;

    // A flutter for springs and tunnels: the response fed back on itself.
    if (space.echoMs > 0.0f) {
        const int echo = static_cast<int>(space.echoMs * 0.001f * rate);
        for (size_t n = static_cast<size_t>(echo); n < ir.size(); ++n)
            ir[n] += 0.5f * ir[n - static_cast<size_t>(echo)];
    }

    // Fade the last 15 % out so a truncated response never ends on a step.
    const int fade = std::max(1, length * 15 / 100);
    for (int n = length - fade; n < length; ++n) {
        const float x = static_cast<float>(n - (length - fade)) / static_cast<float>(fade);
        ir[static_cast<size_t>(n)] *= 0.5f * (1.0f + std::cos(kPi * x));
    }

    float energy = 0.0f;
    for (float v : ir)
        energy += v * v;
    if (energy > 0.0f) {
        const float scale = 1.0f / std::sqrt(energy);
        for (float& v : ir)
            v *= scale;
    }
    return ir;
}

// ---- HybridReverb -------------------------------------------------------------------------

HybridReverb::HybridReverb() {
    initEffect();
}

std::vector<SlotInfo> HybridReverb::slotInfos() const {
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
    std::vector<std::string> spaceNames;
    for (const auto& space : spaces())
        spaceNames.emplace_back(space.name);

    infos[kRoutingSlot] =
        discrete("Routing", {"Serial", "Parallel", "Algorithm", "Convolution"}, 1);
    infos[kBlendSlot] = linear("Blend", "", 0.0f, 1.0f, 0.5f);
    infos[kSpaceSlot] = discrete("Space", spaceNames, 2);
    infos[kPredelaySlot] = linear("Predelay", "ms", 0.0f, 250.0f, 10.0f);
    infos[kSizeSlot] = linear("Size", "", 0.0f, 100.0f, 50.0f);
    infos[kDecaySlot] = logarithmic("Decay", "s", 0.2f, 30.0f, 2.5f, 2.0f);
    infos[kDiffusionSlot] = linear("Diffusion", "", 0.0f, 100.0f, 70.0f);
    infos[kDampingSlot] = linear("Damping", "", 0.0f, 100.0f, 35.0f);
    infos[kModulationSlot] = linear("Modulation", "", 0.0f, 100.0f, 25.0f);
    infos[kFreezeSlot] = discrete("Freeze", {"Off", "On"}, 0);
    infos[kLowCutSlot] = logarithmic("Low Cut", "Hz", 20.0f, 1000.0f, 80.0f, 150.0f);
    infos[kHighCutSlot] = logarithmic("High Cut", "Hz", 1000.0f, 20000.0f, 12000.0f, 6000.0f);
    infos[kWidthSlot] = linear("Width", "", 0.0f, 200.0f, 100.0f);
    infos[kDuckingSlot] = linear("Ducking", "", 0.0f, 100.0f, 0.0f);
    infos[kMixSlot] = linear("Mix", "", 0.0f, 1.0f, 0.3f);
    infos[kOutputSlot] = linear("Output", "dB", -24.0f, 12.0f, 0.0f);
    return infos;
}

int HybridReverb::choice(int slot) const {
    const int count = static_cast<int>(slotInfo(slot).choices.size());
    return std::clamp(
        static_cast<int>(std::lround(parameterValue(slot) * static_cast<float>(count - 1))), 0,
        count - 1);
}

float HybridReverb::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domainForSlot(slot));
}

void HybridReverb::onPrepare(double sampleRate, int) {
    if (sampleRate != preparedRate_) {
        kernels_.assign(spaces().size(), {});
        int maxPartitions = 1;
        for (size_t s = 0; s < spaces().size(); ++s)
            for (int c = 0; c < 2; ++c) {
                auto& kernel = kernels_[s][static_cast<size_t>(c)];
                PartitionedConvolver::makeKernel(synthesiseSpace(spaces()[s], c, sampleRate),
                                                 kernel);
                maxPartitions = std::max(maxPartitions, kernel.largePartitions);
            }
        for (auto& convolver : convolvers_)
            convolver.prepare(maxPartitions);
        fdn_.prepare(sampleRate);
        const int predelaySize = nextPowerOfTwo(static_cast<int>(0.26 * sampleRate) + 2);
        predelay_.assign(static_cast<size_t>(predelaySize) * 2, 0.0f);
        predelayMask_ = predelaySize - 1;
        preparedRate_ = sampleRate;
    }
    onReset();
}

void HybridReverb::onReset() {
    for (auto& convolver : convolvers_)
        convolver.reset();
    fdn_.reset();
    std::fill(predelay_.begin(), predelay_.end(), 0.0f);
    predelayWrite_ = 0;
    hpS1_.fill(0.0f);
    hpS2_.fill(0.0f);
    lpS1_.fill(0.0f);
    lpS2_.fill(0.0f);
    duckEnvelope_ = 0.0f;
    primed_ = false;
}

void HybridReverb::processAudio(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), 2);
    if (channels <= 0 || predelay_.empty() || kernels_.empty())
        return;
    const double sampleRate = std::max(1.0, currentSampleRate());

    const auto routing = static_cast<Routing>(choice(kRoutingSlot));
    const float blend = std::clamp(real(kBlendSlot), 0.0f, 1.0f);
    float convTarget = 1.0f - blend;
    float algoTarget = blend;
    if (routing == Routing::Algorithm) {
        convTarget = 0.0f;
        algoTarget = 1.0f;
    } else if (routing == Routing::Convolution) {
        convTarget = 1.0f;
        algoTarget = 0.0f;
    }
    const bool runConvolution = routing != Routing::Algorithm;
    const bool runAlgorithm = routing != Routing::Convolution;
    const bool serial = routing == Routing::Serial;

    const auto& kernel = kernels_[static_cast<size_t>(choice(kSpaceSlot))];
    convolvers_[0].setKernel(&kernel[0]);
    convolvers_[1].setKernel(&kernel[1]);

    const FdnReverb::Settings fdnSettings{
        .size = real(kSizeSlot) / 100.0f,
        .decaySeconds = real(kDecaySlot),
        .diffusion = real(kDiffusionSlot) / 100.0f,
        .damping = real(kDampingSlot) / 100.0f,
        .modulation = real(kModulationSlot) / 100.0f,
        .freeze = choice(kFreezeSlot) == 1,
    };
    fdn_.update(fdnSettings);

    const int predelaySamples = std::clamp(
        static_cast<int>(real(kPredelaySlot) * 0.001 * sampleRate), 0, predelayMask_ - 1);
    const auto rate = static_cast<float>(sampleRate);
    const float k = std::sqrt(2.0f);
    const float gHp = std::tan(kPi * std::min(real(kLowCutSlot), rate * 0.45f) / rate);
    const float gLp = std::tan(kPi * std::min(real(kHighCutSlot), rate * 0.45f) / rate);

    const float mix = std::clamp(real(kMixSlot), 0.0f, 1.0f);
    const float dryTarget = std::cos(mix * kPi * 0.5f);
    const float wetTarget = std::sin(mix * kPi * 0.5f);
    const float widthTarget = real(kWidthSlot) / 100.0f;
    const float outputTarget = dbToGain(real(kOutputSlot));
    const float ducking = real(kDuckingSlot) / 100.0f;
    const float smooth = smoothingCoef(0.02, sampleRate);
    const float duckAttack = smoothingCoef(0.005, sampleRate);
    const float duckRelease = smoothingCoef(0.3, sampleRate);

    if (!primed_) {
        // The first block starts where the controls are, not glides to them.
        convGain_ = convTarget;
        algoGain_ = algoTarget;
        dryGain_ = dryTarget;
        wetGain_ = wetTarget;
        width_ = widthTarget;
        outputGain_ = outputTarget;
        primed_ = true;
    }

    float* left = context.audio.channel(0);
    float* right = channels > 1 ? context.audio.channel(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
        const float dryL = left[i];
        const float dryR = right != nullptr ? right[i] : dryL;

        // Wet input: band-limited, then delayed.
        float wetInL =
            svfLowPass(svfHighPass(dryL, gHp, k, hpS1_[0], hpS2_[0]), gLp, k, lpS1_[0], lpS2_[0]);
        float wetInR =
            svfLowPass(svfHighPass(dryR, gHp, k, hpS1_[1], hpS2_[1]), gLp, k, lpS1_[1], lpS2_[1]);
        predelay_[static_cast<size_t>(predelayWrite_ * 2)] = wetInL;
        predelay_[static_cast<size_t>(predelayWrite_ * 2 + 1)] = wetInR;
        const int read = (predelayWrite_ - predelaySamples) & predelayMask_;
        wetInL = predelay_[static_cast<size_t>(read * 2)];
        wetInR = predelay_[static_cast<size_t>(read * 2 + 1)];
        predelayWrite_ = (predelayWrite_ + 1) & predelayMask_;

        float convL = 0.0f, convR = 0.0f;
        if (runConvolution) {
            convL = convolvers_[0].process(wetInL);
            convR = convolvers_[1].process(wetInR);
        }
        float algoL = 0.0f, algoR = 0.0f;
        if (runAlgorithm) {
            if (serial)
                fdn_.process(convL, convR, algoL, algoR, fdnSettings);
            else
                fdn_.process(wetInL, wetInR, algoL, algoR, fdnSettings);
        }

        convGain_ += (convTarget - convGain_) * smooth;
        algoGain_ += (algoTarget - algoGain_) * smooth;
        dryGain_ += (dryTarget - dryGain_) * smooth;
        wetGain_ += (wetTarget - wetGain_) * smooth;
        width_ += (widthTarget - width_) * smooth;
        outputGain_ += (outputTarget - outputGain_) * smooth;

        float wetL = convL * convGain_ + algoL * algoGain_;
        float wetR = convR * convGain_ + algoR * algoGain_;
        const float mid = 0.5f * (wetL + wetR);
        const float side = 0.5f * (wetL - wetR) * width_;
        wetL = mid + side;
        wetR = mid - side;

        // Ducking: the wet signal steps aside while the dry one plays.
        const float level = std::max(std::abs(dryL), std::abs(dryR));
        duckEnvelope_ +=
            (level > duckEnvelope_ ? duckAttack : duckRelease) * (level - duckEnvelope_);
        float duckGain = 1.0f;
        if (ducking > 0.0f) {
            const float levelDb = 20.0f * std::log10(std::max(duckEnvelope_, 1.0e-6f));
            const float amount = std::clamp((levelDb + 48.0f) / 48.0f, 0.0f, 1.0f);
            duckGain = dbToGain(-30.0f * ducking * amount);
        }

        const float outL = (dryL * dryGain_ + wetL * wetGain_ * duckGain) * outputGain_;
        const float outR = (dryR * dryGain_ + wetR * wetGain_ * duckGain) * outputGain_;
        left[i] = sanitise(outL);
        if (right != nullptr)
            right[i] = sanitise(outR);
    }
}

}  // namespace magda::devices::faust
