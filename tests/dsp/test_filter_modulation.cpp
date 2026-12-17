// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: the Filter's built-in LFO, envelope follower and sidechain key.

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <limits>
#include <vector>

#include "DeviceTestBlock.hpp"
#include "devices/faust/effects/Filter.hpp"

namespace {

using Filter = magda::devices::faust::Filter;
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

class FixedTempo final : public magda::sdk::TempoMap {
  public:
    explicit FixedTempo(double bpm) : bpm_(bpm) {}
    double beatsAtSeconds(double seconds) const override {
        return seconds * bpm_ / 60.0;
    }
    double bpmAtSeconds(double) const override {
        return bpm_;
    }

  private:
    double bpm_;
};

void setReal(Filter& filter, int slot, float value) {
    filter.setParameterValue(slot, filter.displayToNormalized(slot, value));
}

void setChoice(Filter& filter, int slot, int choice) {
    const int count = static_cast<int>(filter.slotInfo(slot).choices.size());
    filter.setParameterValue(slot, static_cast<float>(choice) / static_cast<float>(count - 1));
}

std::unique_ptr<Filter> makeFilter() {
    auto filter = std::make_unique<Filter>();
    filter->prepare({.sampleRate = kRate, .maximumBlockSize = kBlock});
    setReal(*filter, Filter::kCutoffSlot, 500.0f);
    return filter;
}

/// Runs @p blocks blocks of a steady sine at @p level, with an optional key, and returns the
/// cutoff the modulation played after each.
std::vector<float> run(Filter& filter, int blocks, float level, const float* keyLevel = nullptr,
                       const magda::sdk::TempoMap* tempo = nullptr, bool playing = false,
                       std::vector<float>* leftOut = nullptr,
                       std::vector<float>* rightOut = nullptr) {
    std::vector<float> cutoffs;
    juce::AudioBuffer<float> buffer(2, kBlock);
    juce::AudioBuffer<float> key(1, kBlock);
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < kBlock; ++i) {
            const float sample = level * std::sin(static_cast<float>(b * kBlock + i) * 0.05f);
            buffer.setSample(0, i, sample);
            buffer.setSample(1, i, sample);
            key.setSample(0, i, keyLevel ? *keyLevel : 0.0f);
        }
        magda::test::DeviceTestBlock block(buffer, kBlock);
        if (keyLevel != nullptr)
            block.setSidechain(key);
        block.context.tempoMap = tempo;
        block.context.isPlaying = playing;
        block.context.timelineStartSeconds = b * kBlock / kRate;
        filter.process(block.context);
        cutoffs.push_back(filter.modulatedCutoffHz());
        for (int i = 0; i < kBlock; ++i) {
            if (leftOut)
                leftOut->push_back(buffer.getSample(0, i));
            if (rightOut)
                rightOut->push_back(buffer.getSample(1, i));
        }
    }
    return cutoffs;
}

}  // namespace

TEST_CASE("The Filter's modulation stays off until an amount is set", "[faust][filter][mod]") {
    auto filter = makeFilter();
    const auto cutoffs = run(*filter, 4, 0.5f);
    CHECK(std::isnan(cutoffs.back()));
}

TEST_CASE("The Filter's LFO sweeps the cutoff around the knob", "[faust][filter][mod]") {
    auto filter = makeFilter();
    setReal(*filter, Filter::kLfoAmountSlot, 0.5f);  // Two octaves either way.
    setReal(*filter, Filter::kLfoRateSlot, 4.0f);
    const auto cutoffs = run(*filter, static_cast<int>(kRate / kBlock), 0.5f);
    const auto [low, high] = std::minmax_element(cutoffs.begin(), cutoffs.end());
    CHECK(*low < 500.0f / 3.0f);
    CHECK(*low > 500.0f / 4.5f);
    CHECK(*high > 500.0f * 3.0f);
    CHECK(*high < 500.0f * 4.5f);
}

TEST_CASE("A synced LFO follows the song's beats", "[faust][filter][mod]") {
    auto filter = makeFilter();
    setReal(*filter, Filter::kLfoAmountSlot, 0.5f);  // Two octaves either way.
    setChoice(*filter, Filter::kLfoSyncSlot, 1);
    setChoice(*filter, Filter::kLfoDivisionSlot, 8);  // 1/4: one cycle per beat.
    setChoice(*filter, Filter::kLfoShapeSlot, static_cast<int>(Filter::LfoShape::SawUp));
    FixedTempo tempo(120.0);
    const auto cutoffs = run(*filter, 200, 0.5f, nullptr, &tempo, true);
    for (int b = 0; b < 200; b += 7) {
        // The last chunk of the block starts where the cutoff was last set.
        const double seconds = (b * kBlock + kBlock - Filter::kModChunk) / kRate;
        const double beats = seconds * 2.0;
        const double phase = beats - std::floor(beats);
        const float expected =
            500.0f * std::exp2(0.5f * Filter::kLfoOctaves * static_cast<float>(2.0 * phase - 1.0));
        CHECK(std::abs(std::log2(cutoffs[static_cast<size_t>(b)] / expected)) < 0.01f);
    }
}

TEST_CASE("The envelope follower opens the Filter as the input gets louder",
          "[faust][filter][mod]") {
    auto filter = makeFilter();
    setReal(*filter, Filter::kEnvAmountSlot, 1.0f);
    const float quiet = run(*filter, 40, 0.0f).back();
    const float loud = run(*filter, 40, 0.9f).back();
    CHECK(std::abs(quiet - 500.0f) < 0.01f);
    CHECK(loud > 500.0f * 16.0f);
}

TEST_CASE("A sidechain key drives the envelope and never replaces the Filter's input",
          "[faust][filter][mod][sidechain]") {
    auto filter = makeFilter();
    setReal(*filter, Filter::kEnvAmountSlot, -1.0f);  // Ducks the cutoff.
    setChoice(*filter, Filter::kEnvSourceSlot, 1);
    const float silentKey = 0.0f;
    const float loudKey = 0.9f;
    const float withSilentKey = run(*filter, 40, 0.9f, &silentKey).back();
    std::vector<float> left, right;
    const float withLoudKey =
        run(*filter, 40, 0.9f, &loudKey, nullptr, false, &left, &right).back();
    CHECK(std::abs(withSilentKey - 500.0f) < 0.01f);  // The loud input itself is ignored.
    CHECK(withLoudKey < 500.0f / 16.0f);
    // Both channels saw the same input, so the key took neither's place.
    for (size_t i = 0; i < left.size(); ++i)
        REQUIRE(left[i] == right[i]);
}
