// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: a bus ("glue") compressor of our own, native, no Faust engine.

#pragma once

#include <array>
#include <atomic>
#include <magda/sdk/audio/BufferView.hpp>
#include <vector>

#include "devices/DeviceReadings.hpp"
#include "devices/faust/CompiledEffect.hpp"

namespace magda::devices::faust {

/**
 * @brief The bus compressor's signal path, apart from the device so a test can drive it.
 *
 * A stereo-linked peak detector on the key (the input, or a sidechain), high-passed, feeds a
 * soft-knee gain computer in dB. Gain reduction rises at Attack and falls at Release; Auto runs
 * a fast and a slow release together so a lone peak lets go quickly while steady pressure
 * recovers slowly. Range caps the reduction, Makeup lifts the result, the soft clip rounds off
 * what crosses full scale, and Mix blends the dry signal back in.
 */
class BusCompressorCore {
  public:
    struct Settings {
        float thresholdDb = -10.0f;
        float ratio = 2.0f;
        float attackMs = 3.0f;
        float releaseMs = 1200.0f;  // <= 0 is Auto
        float makeupDb = 0.0f;
        float rangeDb = 60.0f;
        float mix = 1.0f;
        float keyHighPassHz = 20.0f;
        bool softClip = false;
    };

    static constexpr float kKneeDb = 6.0f;

    void prepare(double sampleRate, int maxBlockSize);
    void reset();
    /// Processes @p audio in place, keyed by @p key when it has channels; returns the deepest
    /// gain reduction of the block, in dB (>= 0).
    float process(magda::BufferView audio, const magda::ConstBufferView* key, int numSamples,
                  const Settings& settings);

    /// The static curve: dB of reduction for a key level of @p levelDb.
    static float reductionDb(float levelDb, float thresholdDb, float ratio);
    static float softClip(float sample);

  private:
    double sampleRate_ = 48000.0;
    float reduction_ = 0.0f;
    float slowReduction_ = 0.0f;
    // The key's 2-pole high-pass, per key channel (TPT state-variable).
    std::array<float, 2> hpS1_{};
    std::array<float, 2> hpS2_{};
};

class BusCompressor : public CompiledEffect {
  public:
    static constexpr const char* xmlTypeName = "magda_bus_compressor";

    BusCompressor();

    static constexpr int kThresholdSlot = 0;
    static constexpr int kRatioSlot = 1;
    static constexpr int kAttackSlot = 2;
    static constexpr int kReleaseSlot = 3;
    static constexpr int kMakeupSlot = 4;
    static constexpr int kRangeSlot = 5;
    static constexpr int kMixSlot = 6;
    static constexpr int kKeyHighPassSlot = 7;
    static constexpr int kSoftClipSlot = 8;
    static constexpr int kHostSlotCount = 9;

    static constexpr std::array<float, 4> kRatios{1.5f, 2.0f, 4.0f, 10.0f};
    static constexpr std::array<float, 7> kAttacksMs{0.03f, 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f};
    /// The last is Auto.
    static constexpr std::array<float, 7> kReleasesMs{100.0f, 200.0f,  400.0f, 600.0f,
                                                      800.0f, 1200.0f, 0.0f};

    float getGainReductionDb() const {
        return gainReductionDb_.load(std::memory_order_relaxed);
    }

    std::string devicePluginId() const override {
        return xmlTypeName;
    }
    std::string deviceName() const override {
        return "Bus Compressor";
    }

    sdk::DeviceTelemetry* telemetry(std::string_view key) override {
        return key == ReadingsTelemetry::kKey ? &readings_ : nullptr;
    }
    const sdk::DeviceTelemetry* telemetry(std::string_view key) const override {
        return key == ReadingsTelemetry::kKey ? &readings_ : nullptr;
    }

  protected:
    std::vector<SlotInfo> slotInfos() const override;
    const char* slotIdPrefix() const override {
        return "magda_bus_compressor_";
    }
    sdk::SidechainPort sidechainPort() const override {
        return sdk::monoAudioSidechain;
    }
    bool dspReadsSidechain() const override {
        return false;
    }
    void onPrepare(double sampleRate, int maximumBlockSize) override;
    void onReset() override;
    void processAudio(sdk::ProcessContext& context) override;

  private:
    int choice(int slot) const;

    BusCompressorCore core_;
    std::atomic<float> gainReductionDb_{0.0f};
    ReadingsTelemetry readings_{[this] {
        return std::vector<DeviceReading>{{"gainReduction", "dB", getGainReductionDb()}};
    }};
};

}  // namespace magda::devices::faust
