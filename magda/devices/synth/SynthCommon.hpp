// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: what our instruments share: controls, envelopes, a voice filter. JUCE-free.

#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <magda/sdk/device/Device.hpp>
#include <numbers>
#include <string>
#include <vector>

namespace magda::devices::synth {

sdk::ParameterDescriptor number(std::string name, std::string unit, float lo, float hi, float def,
                                sdk::ParameterScale scale = sdk::ParameterScale::Linear,
                                float anchor = 0.0f);
sdk::ParameterDescriptor menu(std::string name, const std::vector<std::string>& labels, int def);

/// An instrument's controls: descriptors, normalized values, real values.
class Instrument : public sdk::Device {
  public:
    Instrument(std::string pluginId, std::string name,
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
    sdk::DeviceProperties instrumentProperties() const;

    std::string pluginId_;
    std::string name_;

  private:
    std::vector<sdk::ParameterDescriptor> descriptors_;
    std::vector<sdk::ParameterDomain> domains_;
    std::vector<std::atomic<float>> values_;
};

/// Attack, decay, sustain, release: a linear attack, exponential decay and release.
struct Adsr {
    enum class Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Stage::Idle;
    double level = 0.0;
    double attackStep = 1.0, decayCoef = 0.0, sustain = 1.0, releaseCoef = 0.0;

    void set(double sampleRate, double attackMs, double decayMs, double sustainLevel,
             double releaseMs);
    void gate(bool on) {
        if (on)
            stage = Stage::Attack;
        else if (stage != Stage::Idle)
            stage = Stage::Release;
    }
    bool idle() const {
        return stage == Stage::Idle;
    }
    double next() {
        switch (stage) {
            case Stage::Idle:
                return 0.0;
            case Stage::Attack:
                level += attackStep;
                if (level >= 1.0) {
                    level = 1.0;
                    stage = Stage::Decay;
                }
                break;
            case Stage::Decay:
                level = sustain + (level - sustain) * decayCoef;
                if (level - sustain < 1e-4)
                    stage = Stage::Sustain;
                break;
            case Stage::Sustain:
                level = sustain;
                break;
            case Stage::Release:
                level *= releaseCoef;
                if (level < 1e-5) {
                    level = 0.0;
                    stage = Stage::Idle;
                }
                break;
        }
        return level;
    }
};

/// A state-variable filter (trapezoidal), low, band, high or notch from one state.
struct Svf {
    enum Mode { Low12, Low24, Band, High, Notch };
    double ic1 = 0.0, ic2 = 0.0, ic3 = 0.0, ic4 = 0.0;
    double g = 0.0, k = 2.0, a1 = 0.0, a2 = 0.0, a3 = 0.0;

    void set(double hz, double resonance, double sampleRate) {
        hz = std::clamp(hz, 10.0, sampleRate * 0.45);
        g = std::tan(std::numbers::pi * hz / sampleRate);
        k = 2.0 - 1.96 * std::clamp(resonance, 0.0, 1.0);
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() {
        ic1 = ic2 = ic3 = ic4 = 0.0;
    }
    double process(double x, int mode) {
        auto stage = [this](double in, double& s1, double& s2, double& bp, double& lp) {
            const double v3 = in - s2;
            bp = a1 * s1 + a2 * v3;
            lp = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0 * bp - s1;
            s2 = 2.0 * lp - s2;
        };
        double bp, lp;
        stage(x, ic1, ic2, bp, lp);
        switch (mode) {
            case Low24: {
                double bp2, lp2;
                stage(lp, ic3, ic4, bp2, lp2);
                return lp2;
            }
            case Band:
                return bp;
            case High:
                return x - k * bp - lp;
            case Notch:
                return x - k * bp;
            default:
                return lp;
        }
    }
};

inline double noteHz(double note) {
    return 440.0 * std::exp2((note - 69.0) / 12.0);
}

}  // namespace magda::devices::synth
