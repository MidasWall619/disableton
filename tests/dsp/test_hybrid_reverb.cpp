// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Hybrid Reverb and its two engines.

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/HybridReverb.hpp"

namespace {

using magda::devices::faust::FdnReverb;
using magda::devices::faust::HybridReverb;
using magda::devices::faust::PartitionedConvolver;
constexpr double kRate = 48000.0;

float rms(const std::vector<float>& x, size_t from, size_t to) {
    double sum = 0.0;
    for (size_t i = from; i < to; ++i)
        sum += static_cast<double>(x[i]) * x[i];
    return static_cast<float>(std::sqrt(sum / static_cast<double>(to - from)));
}

float db(float x) {
    return 20.0f * std::log10(std::max(x, 1.0e-12f));
}

void setReal(HybridReverb& reverb, int slot, float value) {
    reverb.setParameterValue(slot, reverb.displayToNormalized(slot, value));
}

void setChoice(HybridReverb& reverb, int slot, int choice) {
    const int count = static_cast<int>(reverb.slotInfo(slot).choices.size());
    reverb.setParameterValue(slot, static_cast<float>(choice) / static_cast<float>(count - 1));
}

/// Renders @p input (mono, sent to both channels) through @p reverb in blocks of @p block.
std::vector<float> render(HybridReverb& reverb, const std::vector<float>& input, int block = 300) {
    std::vector<float> out;
    juce::AudioBuffer<float> buffer(2, block);
    for (size_t start = 0; start < input.size(); start += static_cast<size_t>(block)) {
        const int count = static_cast<int>(std::min<size_t>(block, input.size() - start));
        for (int i = 0; i < count; ++i) {
            buffer.setSample(0, i, input[start + static_cast<size_t>(i)]);
            buffer.setSample(1, i, input[start + static_cast<size_t>(i)]);
        }
        magda::test::DeviceTestBlock blockView(buffer, count);
        reverb.process(blockView.context);
        for (int i = 0; i < count; ++i)
            out.push_back(buffer.getSample(0, i));
    }
    return out;
}

std::unique_ptr<HybridReverb> makeReverb() {
    auto reverb = std::make_unique<HybridReverb>();
    reverb->prepare({.sampleRate = kRate, .maximumBlockSize = 512});
    return reverb;
}

}  // namespace

namespace {
/// The worst difference between the convolver and direct convolution, for an @p irLength IR.
float worstConvolverError(size_t irLength, size_t inputLength) {
    std::vector<float> ir(irLength);
    std::uint32_t seed = 12345;
    const auto random = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / static_cast<float>(1 << 24) - 0.5f;
    };
    for (auto& v : ir)
        v = random() * std::exp(-static_cast<float>(&v - ir.data()) / 800.0f);
    std::vector<float> input(inputLength);
    for (auto& v : input)
        v = random();

    PartitionedConvolver::Kernel kernel;
    PartitionedConvolver::makeKernel(ir, kernel);
    PartitionedConvolver convolver;
    convolver.prepare(kernel.largePartitions);
    convolver.setKernel(&kernel);

    float worst = 0.0f;
    for (size_t n = 0; n < input.size(); ++n) {
        const float got = convolver.process(input[n]);
        double expected = 0.0;
        for (size_t t = 0; t < ir.size() && t <= n; ++t)
            expected += static_cast<double>(ir[t]) * input[n - t];
        worst = std::max(worst, std::abs(got - static_cast<float>(expected)));
    }
    return worst;
}
}  // namespace

TEST_CASE("The partitioned convolver matches direct convolution with no delay",
          "[disableton][hybrid_reverb]") {
    // Head and small partitions only.
    CHECK(worstConvolverError(1500, 5000) < 1.0e-4f);
    // All three parts, the large partitions included.
    CHECK(worstConvolverError(9000, 14000) < 1.0e-4f);
}

TEST_CASE("The algorithmic reverb decays by 60 dB over its decay time",
          "[disableton][hybrid_reverb]") {
    FdnReverb fdn;
    fdn.prepare(kRate);
    const FdnReverb::Settings settings{.size = 0.5f,
                                       .decaySeconds = 1.0f,
                                       .diffusion = 0.7f,
                                       .damping = 0.0f,
                                       .modulation = 0.0f,
                                       .freeze = false};
    fdn.update(settings);
    std::vector<float> out;
    for (int n = 0; n < static_cast<int>(kRate * 1.5); ++n) {
        float l = 0.0f, r = 0.0f;
        const float in = n < 48 ? 1.0f : 0.0f;
        fdn.process(in, in, l, r, settings);
        out.push_back(l);
    }
    const float early = rms(out, 9600, 14400);  // 0.2 to 0.3 s
    const float late = rms(out, 57600, 62400);  // 1.2 to 1.3 s
    CHECK(std::abs((db(early) - db(late)) - 60.0f) < 8.0f);
}

TEST_CASE("Freeze holds the algorithmic reverb's tail", "[disableton][hybrid_reverb]") {
    FdnReverb fdn;
    fdn.prepare(kRate);
    FdnReverb::Settings settings{.decaySeconds = 3.0f, .damping = 0.3f, .modulation = 0.2f};
    fdn.update(settings);
    std::vector<float> out;
    for (int n = 0; n < static_cast<int>(kRate * 3.0); ++n) {
        if (n == static_cast<int>(kRate * 0.3)) {
            settings.freeze = true;
            fdn.update(settings);
        }
        float l = 0.0f, r = 0.0f;
        const float in = n < 4800 ? std::sin(n * 0.03f) : 0.0f;
        fdn.process(in, in, l, r, settings);
        out.push_back(l);
    }
    const float atFreeze = rms(out, 14400, 24000);
    const float later = rms(out, 129600, 139200);
    CHECK(std::abs(db(atFreeze) - db(later)) < 3.0f);
}

TEST_CASE("Every built-in space is energy-normalised and as long as it says",
          "[disableton][hybrid_reverb]") {
    for (const auto& space : HybridReverb::spaces()) {
        INFO(space.name);
        for (int channel = 0; channel < 2; ++channel) {
            const auto ir = HybridReverb::synthesiseSpace(space, channel, kRate);
            CHECK(ir.size() == static_cast<size_t>(space.seconds * static_cast<float>(kRate)));
            double energy = 0.0;
            for (float v : ir) {
                REQUIRE(std::isfinite(v));
                energy += static_cast<double>(v) * v;
            }
            CHECK(std::abs(energy - 1.0) < 1.0e-3);
        }
        const auto left = HybridReverb::synthesiseSpace(space, 0, kRate);
        const auto right = HybridReverb::synthesiseSpace(space, 1, kRate);
        CHECK(left != right);  // the two sides differ, for width
    }
}

TEST_CASE("The Hybrid Reverb passes the dry signal untouched at zero mix",
          "[disableton][hybrid_reverb]") {
    auto reverb = makeReverb();
    setReal(*reverb, HybridReverb::kMixSlot, 0.0f);
    std::vector<float> input(4800);
    for (size_t i = 0; i < input.size(); ++i)
        input[i] = 0.5f * std::sin(static_cast<float>(i) * 0.1f);
    const auto out = render(*reverb, input);
    for (size_t i = 0; i < input.size(); ++i)
        REQUIRE(std::abs(out[i] - input[i]) < 1.0e-6f);
}

TEST_CASE("Every routing and space rings out and stays finite", "[disableton][hybrid_reverb]") {
    for (int routing = 0; routing < 4; ++routing) {
        for (int space = 0; space < static_cast<int>(HybridReverb::spaces().size()); ++space) {
            INFO("routing " << routing << " space " << space);
            auto reverb = makeReverb();
            setReal(*reverb, HybridReverb::kMixSlot, 1.0f);
            setChoice(*reverb, HybridReverb::kRoutingSlot, routing);
            setChoice(*reverb, HybridReverb::kSpaceSlot, space);
            std::vector<float> input(static_cast<size_t>(kRate), 0.0f);
            for (int i = 0; i < 480; ++i)
                input[static_cast<size_t>(i)] = std::sin(i * 0.2f);
            const auto out = render(*reverb, input, 333);
            for (float v : out)
                REQUIRE(std::isfinite(v));
            const float tail = rms(out, 4800, 14400);  // 0.1 to 0.3 s
            CHECK(db(tail) > -60.0f);
            CHECK(db(tail) < 0.0f);
        }
    }
}

TEST_CASE("Ducking lowers the Hybrid Reverb while the input plays", "[disableton][hybrid_reverb]") {
    const auto wetWhilePlaying = [](float ducking) {
        auto reverb = makeReverb();
        setReal(*reverb, HybridReverb::kMixSlot, 1.0f);  // wet only
        setReal(*reverb, HybridReverb::kDuckingSlot, ducking);
        std::vector<float> input(static_cast<size_t>(kRate), 0.0f);
        for (size_t i = 0; i < input.size(); ++i)
            input[i] = 0.5f * std::sin(static_cast<float>(i) * 0.05f);
        const auto out = render(*reverb, input);
        return rms(out, 24000, 48000);
    };
    CHECK(db(wetWhilePlaying(100.0f)) < db(wetWhilePlaying(0.0f)) - 15.0f);
}
