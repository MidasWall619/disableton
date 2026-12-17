// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

// DISABLETON: waveshapers with first-order antiderivative anti-aliasing, for our native devices.

#pragma once

#include <cmath>

namespace magda::devices::faust {

/**
 * @brief One channel's shaper: soft (tanh), warm (tanh around a bias, so even harmonics) or hard
 *        (clip). Antiderivative anti-aliasing keeps loud drive clean without oversampling, at the
 *        cost of half a sample of delay.
 */
class AdaaShaper {
  public:
    enum class Curve { Soft, Warm, Hard };

    void reset() {
        previous_ = 0.0;
        previousIntegral_ = integral(0.0);
    }

    void setCurve(Curve curve) {
        if (curve != curve_) {
            curve_ = curve;
            previousIntegral_ = integral(previous_);
        }
    }

    float process(float in) {
        // Double precision: the difference of two large integrals over a small step.
        const double x = in;
        const double integralNow = integral(x);
        const double dx = x - previous_;
        const double y = std::abs(dx) > 1.0e-5 ? (integralNow - previousIntegral_) / dx
                                               : shape(static_cast<float>(0.5 * (x + previous_)));
        previous_ = x;
        previousIntegral_ = integralNow;
        return static_cast<float>(y);
    }

    float shape(float x) const {
        switch (curve_) {
            case Curve::Soft:
                return std::tanh(x);
            case Curve::Warm:
                return std::tanh(x + kBias) - std::tanh(kBias);
            case Curve::Hard:
                return x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
        }
        return x;
    }

  private:
    static constexpr float kBias = 0.3f;

    static double logCosh(double x) {
        const double a = std::abs(x);
        // log(cosh x) = |x| + log(1 + e^(-2|x|)) - log 2, safe for large x.
        return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453;
    }

    double integral(double x) const {
        switch (curve_) {
            case Curve::Soft:
                return logCosh(x);
            case Curve::Warm:
                return logCosh(x + kBias) - std::tanh(static_cast<double>(kBias)) * x;
            case Curve::Hard:
                return std::abs(x) <= 1.0 ? 0.5 * x * x : std::abs(x) - 0.5;
        }
        return 0.5 * x * x;
    }

    Curve curve_ = Curve::Soft;
    double previous_ = 0.0;
    double previousIntegral_ = 0.0;
};

}  // namespace magda::devices::faust
