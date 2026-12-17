// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/synth/String.hpp"

#include <complex>

namespace magda::devices::synth {

namespace {

constexpr double kTwoPi = 2.0 * std::numbers::pi;
constexpr int kControlBlock = 16;
constexpr int kLineMask = 8192 - 1;
constexpr double kSilence = 1e-5;

/// Phase delay, in samples, of the first-order all-pass (a + z^-1) / (1 + a z^-1) at @p w.
double allpassDelay(double a, double w) {
    const std::complex<double> z = std::polar(1.0, -w);
    return -std::arg((a + z) / (1.0 + a * z)) / w;
}

/// Phase delay of the one-pole low-pass (1 - b) / (1 - b z^-1) at @p w.
double lowpassDelay(double b, double w) {
    const std::complex<double> z = std::polar(1.0, -w);
    return -std::arg((1.0 - b) / (1.0 - b * z)) / w;
}

/// Body resonances: (Hz, Q, level) x 4 per body.
constexpr double kBodies[5][4][3] = {
    {{100, 8, 1.0}, {200, 10, 0.8}, {400, 6, 0.5}, {2500, 3, 0.2}},     // Guitar
    {{280, 10, 1.0}, {460, 10, 0.9}, {1200, 4, 0.5}, {2800, 3, 0.4}},   // Violin
    {{110, 8, 1.0}, {220, 8, 0.8}, {500, 5, 0.5}, {1800, 3, 0.3}},      // Cello
    {{90, 4, 0.8}, {300, 3, 0.6}, {900, 2, 0.5}, {3000, 2, 0.3}},       // Piano
    {{180, 15, 1.0}, {420, 15, 0.8}, {950, 12, 0.6}, {1900, 10, 0.4}},  // Box
};

using sdk::ParameterScale;

std::vector<sdk::ParameterDescriptor> stringParams() {
    return {
        menu("Exciter", {"Pluck", "Pick", "Hammer", "Bow", "Mallet"}, 0),
        number("Strike Point", "%", 2, 50, 18),
        number("Exciter Tone", "%", 0, 100, 55),
        number("Force", "%", 0, 100, 50),
        number("Decay", "s", 0.1f, 30, 4, ParameterScale::Logarithmic, 2.0f),
        number("Damping", "%", 0, 100, 30),
        number("Stiffness", "%", 0, 100, 0),
        number("Release", "ms", 10, 3000, 150, ParameterScale::Logarithmic, 150.0f),
        menu("Body", {"None", "Guitar", "Violin", "Cello", "Piano", "Box"}, 1),
        number("Body Mix", "%", 0, 100, 50),
        number("Vibrato", "ct", 0, 50, 0),
        number("Vibrato Rate", "Hz", 0.5f, 12, 5),
        number("Velocity", "%", 0, 100, 60),
        number("Tune", "ct", -50, 50, 0),
        number("Width", "%", 0, 100, 50),
        number("Volume", "dB", -36, 6, -6),
    };
}

}  // namespace

void String::Resonator::set(double hz, double q, double gain, double sampleRate) {
    const double w = kTwoPi * std::min(hz, sampleRate * 0.45) / sampleRate;
    const double alpha = std::sin(w) / (2.0 * q);
    b0 = gain * alpha / (1.0 + alpha);
    a1 = -2.0 * std::cos(w) / (1.0 + alpha);
    a2 = (1.0 - alpha) / (1.0 + alpha);
}

String::String() : Instrument(xmlTypeName, "String", stringParams()) {
    for (auto& v : voices_) {
        v.line.assign(kLineSize, 0.0f);
        v.excite.assign(kExciteSize, 0.0f);
    }
}

int String::activeVoices() const {
    return static_cast<int>(
        std::count_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.active; }));
}

void String::prepare(const sdk::PrepareContext& context) {
    sampleRate_ = context.sampleRate;
    dcPole_ = std::exp(-kTwoPi * 10.0 / sampleRate_);
    bodyType_ = -1;
    reset();
}

void String::reset() {
    for (auto& v : voices_) {
        std::fill(v.line.begin(), v.line.end(), 0.0f);
        v.active = false;
        v.exciteLeft = 0;
    }
    for (auto& channel : body_)
        for (auto& r : channel)
            r.x1 = r.x2 = r.y1 = r.y2 = 0.0;
    sustain_ = false;
    bend_ = 0.0;
    dcIn_[0] = dcIn_[1] = dcOut_[0] = dcOut_[1] = 0.0;
}

void String::setBody(int body) {
    if (body == bodyType_)
        return;
    bodyType_ = body;
    if (body <= 0)
        return;
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 4; ++k) {
            const auto& r = kBodies[body - 1][k];
            // The right side sits a little higher, so the body sounds wide.
            body_[size_t(c)][size_t(k)].set(r[0] * (c == 0 ? 1.0 : 1.04), r[1], r[2], sampleRate_);
        }
}

void String::tune(Voice& v, double hz) {
    const double period = std::clamp(sampleRate_ / hz, 4.0, double(kLineSize - 4));
    const double w = kTwoPi / period;
    const double b = damping_ * 0.85;
    const double a = -0.7 * stiffness_;
    const double fixed = lowpassDelay(b, w) + 2.0 * allpassDelay(a, w);
    const double rest = std::max(1.5, period - fixed);
    v.delay = std::max(1, static_cast<int>(std::floor(rest - 0.5)));
    const double d = rest - v.delay;
    v.thiran = (1.0 - d) / (1.0 + d);
    const double t60 = exciter_ == kBow ? std::min(decay_, 0.6) : decay_;
    v.loopGain = std::pow(10.0, -3.0 * period / (t60 * sampleRate_));
    v.damped = std::pow(10.0, -3.0 * period / (std::min(t60, releaseMs_ * 0.001) * sampleRate_));
}

void String::noteOn(int note, double velocity) {
    Voice* target = nullptr;
    for (auto& v : voices_)
        if (v.active && v.note == note)
            target = &v;
    if (target == nullptr)
        for (auto& v : voices_)
            if (!v.active) {
                target = &v;
                break;
            }
    if (target == nullptr)
        for (auto& v : voices_)
            if (target == nullptr ||
                std::pair(v.down, v.age) < std::pair(target->down, target->age))
                target = &v;
    auto& v = *target;
    v.active = v.down = true;
    v.sustained = false;
    v.note = note;
    v.age = ++clock_;
    v.velocity = velocity;
    v.quiet = 0.0;
    v.bowLevel = 0.0;
    v.pan = std::clamp(0.5 + width_ * (note - 60) / 48.0, 0.0, 1.0);

    // The exciter's shape, one period or so long.
    const double hz = noteHz(note + tuneCents_ * 0.01);
    const int period = static_cast<int>(std::clamp(sampleRate_ / hz, 4.0, double(kLineSize - 4)));
    const double vel = 1.0 - velocityAmount_ * (1.0 - velocity);
    const double bright = std::clamp(tone_ * (0.6 + 0.4 * vel), 0.0, 1.0);
    std::fill(v.excite.begin(), v.excite.end(), 0.0f);
    int length = 0;
    const auto pulse = [&](double ms) {
        length = std::clamp(static_cast<int>(ms * 0.001 * sampleRate_), 2, kExciteSize / 2);
        for (int i = 0; i < length; ++i)
            v.excite[size_t(i)] = static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * i / length));
    };
    switch (exciter_) {
        case kPick:
            length = std::clamp(period / 3, 16, kExciteSize / 2);
            for (int i = 0; i < length; ++i)
                v.excite[size_t(i)] = static_cast<float>(random_.nextDouble() * 2.0 - 1.0);
            break;
        case kHammer:
            pulse(4.0 - 3.0 * bright);
            break;
        case kMallet:
            pulse(9.0 - 6.0 * bright);
            break;
        case kBow:
            length = 0;
            break;
        default:  // Pluck
            length = std::clamp(period, 16, kExciteSize / 2);
            for (int i = 0; i < length; ++i)
                v.excite[size_t(i)] = static_cast<float>(random_.nextDouble() * 2.0 - 1.0);
            break;
    }
    // Darken plucks and picks with the tone; pulses carry their tone in their width.
    if (exciter_ == kPluck || exciter_ == kPick) {
        const double c = 0.95 * (1.0 - bright);
        double s = 0.0;
        for (int i = 0; i < length; ++i)
            v.excite[size_t(i)] = static_cast<float>(s = (1.0 - c) * v.excite[size_t(i)] + c * s);
    }
    // Where the string is struck: the reflection from the near end cancels some harmonics.
    const int gap = std::max(1, static_cast<int>(point_ * period));
    const int total = std::min(kExciteSize, length + gap);
    for (int i = total - 1; i >= gap; --i)
        v.excite[size_t(i)] -= v.excite[size_t(i - gap)];
    float peak = 0.0f;
    for (int i = 0; i < total; ++i)
        peak = std::max(peak, std::abs(v.excite[size_t(i)]));
    const float scale = peak > 1e-9f ? static_cast<float>(vel * (0.4 + 0.6 * force_)) / peak : 0.0f;
    for (int i = 0; i < total; ++i)
        v.excite[size_t(i)] *= scale;
    v.exciteLeft = total;
    v.exciteAt = 0;
    tune(v, hz);
}

void String::release(Voice& v) {
    v.down = false;
}

void String::noteOff(int note) {
    for (auto& v : voices_)
        if (v.active && v.down && v.note == note) {
            if (sustain_) {
                v.sustained = true;
                v.down = false;
            } else {
                release(v);
            }
        }
}

void String::handleMidi(const sdk::MidiEvent& event) {
    if (event.isNoteOn()) {
        noteOn(event.noteNumber(), event.velocity() / 127.0);
    } else if (event.isNoteOff()) {
        noteOff(event.noteNumber());
    } else if (event.isController()) {
        const int cc = event.data1();
        if (cc == 64) {
            sustain_ = event.data2() >= 64;
            if (!sustain_)
                for (auto& v : voices_)
                    v.sustained = false;
        } else if (cc == 120) {
            for (auto& v : voices_)
                v.active = false;
        } else if (cc == 123) {
            for (auto& v : voices_)
                if (v.active && v.down)
                    noteOff(v.note);
        }
    } else if (event.isChannelMessage() && (event.status() & 0xF0) == 0xE0) {
        bend_ = ((event.data1() | (event.data2() << 7)) - 8192) / 8192.0 * 2.0;
    }
}

void String::render(float* const* out, int channels, int start, int n) {
    const double b = damping_ * 0.85;
    const double a = -0.7 * stiffness_;
    const double bowTone = 0.9 * (1.0 - tone_);
    for (auto& v : voices_) {
        if (!v.active)
            continue;
        const bool held = v.down || v.sustained;
        for (int i0 = 0; i0 < n; i0 += kControlBlock) {
            const int len = std::min(kControlBlock, n - i0);
            v.vibratoPhase += vibratoRate_ * len / sampleRate_;
            v.vibratoPhase -= std::floor(v.vibratoPhase);
            const double cents =
                tuneCents_ + vibrato_ * std::sin(kTwoPi * v.vibratoPhase) + bend_ * 100.0;
            tune(v, noteHz(v.note + cents * 0.01));
            const double gain = held ? v.loopGain : v.damped;
            const double bowTarget = exciter_ == kBow && held ? 1.0 : 0.0;
            const double bowInject =
                force_ * (1.0 - v.loopGain) * 6.0 * (1.0 - velocityAmount_ * (1.0 - v.velocity));
            const double left = std::cos(v.pan * std::numbers::pi / 2.0) * std::numbers::sqrt2;
            const double right = std::sin(v.pan * std::numbers::pi / 2.0) * std::numbers::sqrt2;
            for (int i = 0; i < len; ++i) {
                const double x = v.line[size_t((v.write - v.delay) & kLineMask)];
                double y = v.thiran * x + v.thiranX - v.thiran * v.thiranY;
                v.thiranX = x;
                v.thiranY = y;
                for (int k = 0; k < 2; ++k) {
                    const double in = y;
                    y = a * in + v.dispX[k] - a * v.dispY[k];
                    v.dispX[k] = in;
                    v.dispY[k] = y;
                }
                v.lp = (1.0 - b) * y + b * v.lp;
                double s = v.lp * gain;
                if (v.exciteLeft > 0) {
                    s += v.excite[size_t(v.exciteAt++)];
                    --v.exciteLeft;
                }
                v.bowLevel += (bowTarget - v.bowLevel) * 0.002;
                if (v.bowLevel > 1e-4) {
                    v.bowTone =
                        (1.0 - bowTone) * (random_.nextDouble() * 2.0 - 1.0) + bowTone * v.bowTone;
                    s += v.bowTone * v.bowLevel * bowInject;
                }
                v.line[size_t(v.write)] = static_cast<float>(s);
                v.write = (v.write + 1) & kLineMask;
                const int at = start + i0 + i;
                out[0][at] += static_cast<float>(s * left);
                if (channels > 1)
                    out[1][at] += static_cast<float>(s * right);
                v.quiet = std::abs(s) < kSilence ? v.quiet + 1.0 : 0.0;
            }
        }
        if (v.quiet > 2048.0 && v.exciteLeft == 0 && v.bowLevel < 1e-4)
            v.active = false;
    }
}

void String::process(sdk::ProcessContext& context) {
    float* const* out = context.audio.channels();
    const int channels = std::min(context.audio.numChannels(), 2);
    const int numSamples = context.numSamples();
    for (int c = 0; c < context.audio.numChannels(); ++c)
        std::fill_n(out[c], numSamples, 0.0f);
    if (channels < 1)
        return;

    exciter_ = choice(kExciter);
    point_ = real(kStrikePoint) * 0.01;
    tone_ = real(kExciterTone) * 0.01;
    force_ = real(kForce) * 0.01;
    decay_ = real(kDecay);
    damping_ = real(kDamping) * 0.01;
    stiffness_ = real(kStiffness) * 0.01;
    releaseMs_ = real(kRelease);
    bodyChoice_ = choice(kBody);
    bodyMix_ = real(kBodyMix) * 0.01;
    vibrato_ = real(kVibrato);
    vibratoRate_ = real(kVibratoRate);
    velocityAmount_ = real(kVelocity) * 0.01;
    tuneCents_ = real(kTune);
    width_ = real(kWidth) * 0.01;
    gain_ = std::pow(10.0, real(kVolume) / 20.0);
    setBody(bodyChoice_);

    int pos = 0;
    if (context.midiIn != nullptr) {
        if (context.midiIn->isAllNotesOff()) {
            sustain_ = false;
            for (auto& v : voices_)
                v.down = v.sustained = false;
        }
        for (int i = 0; i < context.midiIn->size(); ++i) {
            const auto& event = context.midiIn->event(i);
            const int at = std::clamp(static_cast<int>(event.sample), pos, numSamples);
            if (at > pos) {
                render(out, channels, pos, at - pos);
                pos = at;
            }
            handleMidi(event);
        }
    }
    if (pos < numSamples)
        render(out, channels, pos, numSamples - pos);

    // Body, then a DC block and the volume.
    for (int c = 0; c < channels; ++c) {
        auto& resonators = body_[size_t(c)];
        for (int i = 0; i < numSamples; ++i) {
            double x = out[c][i];
            if (bodyChoice_ > 0) {
                double wet = 0.3 * x;
                for (auto& r : resonators)
                    wet += r.process(x) * 1.5;
                x += (wet - x) * bodyMix_;
            }
            const double y = x - dcIn_[c] + dcPole_ * dcOut_[c];
            dcIn_[c] = x;
            dcOut_[c] = y;
            out[c][i] = static_cast<float>(y * gain_);
        }
    }
}

}  // namespace magda::devices::synth
