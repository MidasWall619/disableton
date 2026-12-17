// SPDX-FileCopyrightText: Conceptual Machines
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <atomic>
#include <cstdint>
#include <limits>
#include <magda/sdk/tap/SampleRing.hpp>
#include <string>
#include <vector>

#include "devices/faust/CompiledEffect.hpp"
#include "devices/faust/effects/FilterEngines.hpp"

namespace magda::devices::faust {

/**
 * @brief One device over seven filter engines (SVF, Moog ladder, Korg 35, Oberheim SEM,
 *        Sallen-Key, diode ladder, comb); only the one Engine selects runs compute().
 *
 * Every engine gets the shared zones each block so a switch finds its settings, though its filter
 * state is stale and clicks once. Mode is engine-aware; an unsupported mode falls back to LP.
 */
class Filter : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_filter";

    Filter();

    static constexpr int kCutoffSlot = 0;
    static constexpr int kResonanceSlot = 1;
    static constexpr int kDriveSlot = 2;
    static constexpr int kEngineSlot = 3;
    static constexpr int kModeSlot = 4;
    static constexpr int kLimitSlot = 5;
    static constexpr int kMixSlot = 6;
    /// 2, 4 or 6 poles; only the SVF reads it.
    static constexpr int kPolesSlot = 7;
    // DISABLETON: the built-in modulation. The LFO and the envelope follower move the cutoff in
    // octaves around the Cutoff knob, every kModChunk samples.
    static constexpr int kLfoAmountSlot = 8;
    static constexpr int kLfoRateSlot = 9;
    static constexpr int kLfoSyncSlot = 10;
    static constexpr int kLfoDivisionSlot = 11;
    static constexpr int kLfoShapeSlot = 12;
    static constexpr int kEnvAmountSlot = 13;
    static constexpr int kEnvAttackSlot = 14;
    static constexpr int kEnvReleaseSlot = 15;
    static constexpr int kEnvSourceSlot = 16;
    static constexpr int kHostSlotCount = 17;

    /// Octaves at full LFO Amount (either way) and at full Env Amount.
    static constexpr float kLfoOctaves = 4.0f;
    static constexpr float kEnvOctaves = 5.0f;
    /// Samples between modulation updates.
    static constexpr int kModChunk = 32;
    /// LFO Division choices, in beats.
    static constexpr float kDivisionBeats[] = {
        0.125f, 0.25f / 1.5f, 0.25f, 0.375f, 0.5f / 1.5f, 0.5f,  0.75f, 1.0f / 1.5f,
        1.0f,   1.5f,         2.0f,  4.0f,   8.0f,        16.0f, 32.0f};
    enum class LfoShape { Sine, Triangle, SawUp, SawDown, Square, Random };
    using FilterFamily = faust::FilterFamily;
    static constexpr int kEngineCount = kFilterFamilyCount;

    /// The modes @p engineIndex's dsp declares, so the dropdown never offers one it cannot produce.
    static std::vector<std::string> modeChoicesForEngine(int engineIndex);

    int engineAwareModeSlot() const override {
        return kModeSlot;
    }
    std::vector<std::string> engineModeChoices() const override {
        return modeChoicesForEngine(selectedEngine());
    }

    /// The compiled dsp that plays the Engine, Mode and Poles slots: the SVF is three.
    int activeEngine() const override;
    bool isSlotHiddenForActiveEngine(int slot) const override {
        return slot == kPolesSlot && selectedEngine() != static_cast<int>(FilterFamily::SVF);
    }

    /// The signal in and out, mixed to mono, for the faceplate's spectrum.
    const engine::SampleRing& getPreSpectrumTapBuffer() const {
        return preSpectrumTap_;
    }
    const engine::SampleRing& getPostSpectrumTapBuffer() const {
        return postSpectrumTap_;
    }
    double getSampleRate() const {
        return currentSampleRate();
    }
    /// DISABLETON: the cutoff the modulation last played, in Hz; NaN while nothing modulates.
    float modulatedCutoffHz() const {
        return modulatedCutoffHz_.load(std::memory_order_relaxed);
    }
    /// One LFO cycle's value at @p phase (0..1), -1..1; Random holds @p held.
    static float lfoValue(LfoShape shape, double phase, float held);

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Filter";
    }

  protected:
    ::dsp* createEngineDsp(int engineIndex) const override;
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_filter_";
    }
    int engineCount() const override {
        return kFilterDspCount;
    }
    int engineSlot() const override {
        return kEngineSlot;
    }
    int slotForDspIdx(int idx) const override;
    void writeExtraZones(int engineIndex) override;
    void beforeCompute(sdk::ProcessContext& context, int engineIndex) override;
    void afterCompute(sdk::ProcessContext& context, int engineIndex) override;
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;
    sdk::SidechainPort sidechainPort() const override {
        return sdk::monoAudioSidechain;
    }
    bool dspReadsSidechain() const override {
        return false;
    }

  private:
    /// The Engine slot's choice, which the dsp behind it may not share an index with.
    int selectedEngine() const {
        return CompiledEffect::activeEngine();
    }

    // The dry signal for Mix, one block per channel, sized at prepare so the audio thread
    // never allocates; channels past the capacity stay wet.
    static constexpr int kMaxDryChannels = 8;
    std::vector<float> dry_;
    int dryFrames_ = 0;
    bool modulationActive() const;
    float slotReal(int slot) const;

    double lfoPhase_ = 0.0;
    float lfoHeld_ = 0.0f;
    std::uint32_t random_ = 0x9e3779b9u;
    float envelope_ = 0.0f;
    std::atomic<float> modulatedCutoffHz_{std::numeric_limits<float>::quiet_NaN()};
    engine::SampleRing preSpectrumTap_{8192};
    engine::SampleRing postSpectrumTap_{8192};
};

}  // namespace magda::devices::faust
