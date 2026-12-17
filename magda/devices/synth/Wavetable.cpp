// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/synth/Wavetable.hpp"

#include <bit>
#include <complex>
#include <functional>
#include <magda/sdk/dsp/Fft.hpp>

namespace magda::devices::synth {

namespace {

constexpr double kTwoPi = 2.0 * std::numbers::pi;
constexpr int kBuildSize = 8192;
constexpr int kMaxHarmonic = 1024;
constexpr int kControlBlock = 16;

using Spectrum = std::vector<std::complex<double>>;  // harmonics 0..kMaxHarmonic

/// The harmonics of one cycle drawn as @p shape over x in [0, 1).
Spectrum fromWave(sdk::RealFft& fft, const std::function<double(double)>& shape) {
    std::vector<float> time(kBuildSize), spec(static_cast<size_t>(fft.spectrumValues()));
    for (int i = 0; i < kBuildSize; ++i)
        time[static_cast<size_t>(i)] = static_cast<float>(shape(i / double(kBuildSize)));
    fft.forward(time.data(), spec.data());
    Spectrum s(kMaxHarmonic + 1);
    for (int n = 1; n <= kMaxHarmonic; ++n)
        s[static_cast<size_t>(n)] = {spec[static_cast<size_t>(2 * n)],
                                     spec[static_cast<size_t>(2 * n + 1)]};
    return s;
}

double saw(double x) {
    return 1.0 - 2.0 * x;
}

double tri(double x) {
    return 1.0 - 4.0 * std::abs(x - 0.5);
}

double square(double x) {
    return x < 0.5 ? 1.0 : -1.0;
}

/// Formants (F1, F2, F3 in Hz) of five open vowels, a e i o u.
constexpr double kVowels[5][3] = {
    {800, 1150, 2900}, {400, 1700, 2600}, {300, 2200, 3000}, {450, 800, 2830}, {325, 700, 2530}};

/// Organ stops: the levels of harmonics 1, 2, 3, 4, 6, 8, 10, 12, 16.
constexpr int kStopHarmonics[9] = {1, 2, 3, 4, 6, 8, 10, 12, 16};
constexpr double kStops[4][9] = {{1, 0.6, 0, 0, 0, 0, 0, 0, 0},
                                 {1, 1, 0.8, 0.5, 0, 0, 0, 0, 0},
                                 {1, 0.8, 0.8, 0.8, 0.5, 0.6, 0.3, 0.3, 0},
                                 {0.6, 0.8, 0.4, 1, 0.8, 1, 0.8, 0.9, 0.8}};

/// One frame of table @p t at position @p p (0..1).
Spectrum makeFrame(sdk::RealFft& fft, int t, double p) {
    const auto lerp = [](double a, double b, double f) { return a + (b - a) * f; };
    switch (t) {
        case 0:  // Basic: sine, triangle, saw, square
            return fromWave(fft, [p, lerp](double x) {
                const double s = p * 3.0;
                const double sine = std::sin(kTwoPi * x);
                if (s < 1.0)
                    return lerp(sine, tri(std::fmod(x + 0.25, 1.0)), s);
                if (s < 2.0)
                    return lerp(tri(std::fmod(x + 0.25, 1.0)), saw(x), s - 1.0);
                return lerp(saw(x), square(x), s - 2.0);
            });
        case 1: {  // Pulse: from square to a thin pulse
            const double width = lerp(0.5, 0.03, p);
            return fromWave(fft, [width](double x) { return x < width ? 1.0 : -1.0; });
        }
        case 2: {  // Sync: a saw restarted by the cycle, its own pitch rising
            const double ratio = 1.0 + 7.0 * p;
            return fromWave(fft, [ratio](double x) { return saw(std::fmod(x * ratio, 1.0)); });
        }
        case 3: {  // Fold: a sine driven into a folder
            const double drive = 1.0 + 7.0 * p;
            return fromWave(fft,
                            [drive](double x) { return std::sin(drive * std::sin(kTwoPi * x)); });
        }
        case 4: {  // FM: a sine bent by its second harmonic
            const double index = 6.0 * p;
            return fromWave(fft, [index](double x) {
                return std::sin(kTwoPi * x + index * std::sin(kTwoPi * 2.0 * x));
            });
        }
        case 5: {  // Vowel: a buzz through a mouth moving a-e-i-o-u
            const double v = p * 4.0;
            const int a = std::min(3, static_cast<int>(v));
            const double f = v - a;
            Spectrum s(kMaxHarmonic + 1);
            for (int n = 1; n <= kMaxHarmonic; ++n) {
                const double hz = 110.0 * n;
                double level = 0.0;
                for (int k = 0; k < 3; ++k) {
                    const double centre = lerp(kVowels[a][k], kVowels[a + 1][k], f);
                    const double width = 80.0 + 40.0 * k;
                    level += std::exp(-0.5 * std::pow((hz - centre) / width, 2.0)) / (1.0 + k);
                }
                s[static_cast<size_t>(n)] = std::polar(level / std::sqrt(n) + 0.02 / n, 0.0);
            }
            return s;
        }
        case 6: {  // Harmonics: one bright band sweeping up the series
            const double centre = 1.0 + 40.0 * p * p;
            Spectrum s(kMaxHarmonic + 1);
            for (int n = 1; n <= kMaxHarmonic; ++n) {
                const double level =
                    std::exp(-0.5 * std::pow((n - centre) / (1.0 + 0.15 * centre), 2.0)) +
                    (n == 1 ? 0.4 : 0.0);
                s[static_cast<size_t>(n)] = std::polar(level, -std::numbers::pi / 2.0);
            }
            return s;
        }
        case 7: {  // Organ: from a soft flute to full stops
            const double v = p * 3.0;
            const int a = std::min(2, static_cast<int>(v));
            const double f = v - a;
            Spectrum s(kMaxHarmonic + 1);
            for (int k = 0; k < 9; ++k)
                s[static_cast<size_t>(kStopHarmonics[k])] =
                    std::polar(lerp(kStops[a][k], kStops[a + 1][k], f), -std::numbers::pi / 2.0);
            return s;
        }
        case 8: {  // Digital: a saw in ever fewer steps
            const double steps = std::exp2(lerp(6.0, 1.0, p));
            return fromWave(fft, [steps](double x) { return std::round(saw(x) * steps) / steps; });
        }
        default: {  // Noise: random spectra, a fixed seed per frame
            sdk::Xoshiro256 random(static_cast<std::uint64_t>(1 + std::lround(p * 1000.0)));
            Spectrum s(kMaxHarmonic + 1);
            for (int n = 1; n <= kMaxHarmonic; ++n)
                s[static_cast<size_t>(n)] =
                    std::polar(random.nextDouble() / std::sqrt(n), kTwoPi * random.nextDouble());
            return s;
        }
    }
}

}  // namespace

const std::vector<std::string>& WavetableBank::names() {
    static const std::vector<std::string> kNames = {
        "Basic", "Pulse", "Sync", "Fold", "FM", "Vowel", "Harmonics", "Organ", "Digital", "Noise"};
    return kNames;
}

const WavetableBank& WavetableBank::instance() {
    static const WavetableBank bank;
    return bank;
}

int WavetableBank::lengthOf(int level) {
    return std::clamp(4096 >> level, 256, 2048);
}

int WavetableBank::levelFor(double maxHarmonic) {
    if (maxHarmonic >= kMaxHarmonic)
        return 0;
    if (maxHarmonic < 2.0)
        return kLevels - 1;
    const int level = static_cast<int>(std::ceil(std::log2(kMaxHarmonic / maxHarmonic)));
    return std::clamp(level, 0, kLevels - 1);
}

WavetableBank::WavetableBank() {
    int offset = 0;
    for (int l = 0; l < kLevels; ++l) {
        levelOffset_[static_cast<size_t>(l)] = offset;
        offset += lengthOf(l) + 1;  // one guard sample for interpolation
    }
    frameStride_ = offset;
    const int tables = static_cast<int>(names().size());
    data_.assign(static_cast<size_t>(tables * kFrames * frameStride_), 0.0f);

    sdk::RealFft build;
    build.prepare(kBuildSize);
    std::array<sdk::RealFft, 4> inverse;  // 2048, 1024, 512, 256
    for (int i = 0; i < 4; ++i)
        inverse[static_cast<size_t>(i)].prepare(2048 >> i);

    std::vector<float> spec(2048 + 2), time(2048);
    for (int t = 0; t < tables; ++t) {
        for (int f = 0; f < kFrames; ++f) {
            const auto s = makeFrame(build, t, f / double(kFrames - 1));
            // One gain per frame, from the full-band peak, so levels match across octaves.
            float gain = 1.0f;
            for (int l = 0; l < kLevels; ++l) {
                const int length = lengthOf(l);
                auto& fft = inverse[static_cast<size_t>(std::countr_zero(2048u / length))];
                const int top = std::min(kMaxHarmonic >> l, length / 2 - 1);
                std::fill(spec.begin(), spec.end(), 0.0f);
                for (int n = 1; n <= top; ++n) {
                    spec[static_cast<size_t>(2 * n)] = static_cast<float>(s[size_t(n)].real());
                    spec[static_cast<size_t>(2 * n + 1)] = static_cast<float>(s[size_t(n)].imag());
                }
                fft.inverse(spec.data(), time.data());
                if (l == 0) {
                    float peak = 0.0f;
                    for (int i = 0; i < length; ++i)
                        peak = std::max(peak, std::abs(time[static_cast<size_t>(i)]));
                    gain = peak > 1e-9f ? 1.0f / peak : 0.0f;
                }
                float* dst = data_.data() + (t * kFrames + f) * frameStride_ +
                             levelOffset_[static_cast<size_t>(l)];
                for (int i = 0; i < length; ++i)
                    dst[i] = time[static_cast<size_t>(i)] * gain;
                dst[length] = dst[0];
            }
        }
    }
}

const float* WavetableBank::frame(int table, int frame, int level) const {
    return data_.data() + (table * kFrames + frame) * frameStride_ +
           levelOffset_[static_cast<size_t>(level)];
}

float WavetableBank::read(int table, float position, int level, double phase) const {
    const float fp = std::clamp(position, 0.0f, 1.0f) * (kFrames - 1);
    const int f0 = std::min(static_cast<int>(fp), kFrames - 2);
    const float ff = fp - static_cast<float>(f0);
    const int length = lengthOf(level);
    const double x = phase * length;
    const int i = static_cast<int>(x);
    const float xf = static_cast<float>(x - i);
    const float* a = frame(table, f0, level);
    const float* b = frame(table, f0 + 1, level);
    const float va = a[i] + (a[i + 1] - a[i]) * xf;
    const float vb = b[i] + (b[i + 1] - b[i]) * xf;
    return va + (vb - va) * ff;
}

// ---------------------------------------------------------------------------------------------

namespace {

using sdk::ParameterScale;

std::vector<sdk::ParameterDescriptor> wavetableParams() {
    const auto& tables = WavetableBank::names();
    const auto ms = [](std::string name, float lo, float hi, float def) {
        return number(std::move(name), "ms", lo, hi, def, ParameterScale::Logarithmic);
    };
    std::vector<sdk::ParameterDescriptor> p;
    for (int o = 1; o <= 2; ++o) {
        const std::string osc = "Osc" + std::to_string(o) + " ";
        p.push_back(menu(osc + "Table", tables, o == 1 ? 0 : 1));
        p.push_back(number(osc + "Position", "%", 0, 100, o == 1 ? 60.0f : 0.0f));
        p.push_back(number(osc + "Octave", "", -3, 3, 0));
        p.back().step = 1.0f;
        p.push_back(number(osc + "Semi", "st", -12, 12, 0));
        p.back().step = 1.0f;
        p.push_back(number(osc + "Detune", "ct", -50, 50, o == 1 ? 0.0f : 7.0f));
        p.push_back(number(osc + "Level", "%", 0, 100, o == 1 ? 80.0f : 0.0f));
    }
    p.push_back(number("Sub Level", "%", 0, 100, 0));
    p.push_back(number("Noise Level", "%", 0, 100, 0));
    p.push_back(menu("Unison", {"1", "2", "3", "4", "6", "8"}, 0));
    p.push_back(number("Unison Detune", "ct", 0, 50, 12));
    p.push_back(number("Unison Spread", "%", 0, 100, 60));
    p.push_back(menu("Filter Type", {"Low 12", "Low 24", "Band", "High", "Notch"}, 1));
    p.push_back(number("Cutoff", "Hz", 20, 20000, 6000, ParameterScale::Logarithmic, 1000.0f));
    p.push_back(number("Resonance", "%", 0, 100, 15));
    p.push_back(number("Drive", "dB", 0, 24, 0));
    p.push_back(number("Key Track", "%", 0, 100, 50));
    p.push_back(ms("Amp Attack", 0.5f, 10000, 3));
    p.push_back(ms("Amp Decay", 1, 20000, 600));
    p.push_back(number("Amp Sustain", "%", 0, 100, 80));
    p.push_back(ms("Amp Release", 1, 20000, 250));
    p.push_back(ms("Mod Attack", 0.5f, 10000, 5));
    p.push_back(ms("Mod Decay", 1, 20000, 800));
    p.push_back(number("Mod Sustain", "%", 0, 100, 0));
    p.push_back(ms("Mod Release", 1, 20000, 400));
    p.push_back(number("Env Position", "%", -100, 100, 0));
    p.push_back(number("Env Cutoff", "oct", -6, 6, 0));
    p.push_back(menu("LFO Shape", {"Sine", "Triangle", "Saw", "Square", "Random"}, 0));
    p.push_back(number("LFO Rate", "Hz", 0.05f, 20, 2, ParameterScale::Logarithmic, 1.0f));
    p.push_back(number("LFO Position", "%", 0, 100, 0));
    p.push_back(number("LFO Cutoff", "oct", 0, 4, 0));
    p.push_back(number("LFO Pitch", "ct", 0, 100, 0));
    p.push_back(number("Velocity", "%", 0, 100, 50));
    p.push_back(number("Glide", "ms", 0, 2000, 0));
    p.push_back(number("Volume", "dB", -36, 6, -6));
    return p;
}

constexpr int kUnisonCounts[] = {1, 2, 3, 4, 6, 8};

}  // namespace

Wavetable::Wavetable()
    : Instrument(xmlTypeName, "Wavetable", wavetableParams()), bank_(WavetableBank::instance()) {}

int Wavetable::activeVoices() const {
    return static_cast<int>(
        std::count_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.active; }));
}

void Wavetable::prepare(const sdk::PrepareContext& context) {
    sampleRate_ = context.sampleRate;
    reset();
}

void Wavetable::reset() {
    for (auto& v : voices_)
        v = Voice{};
    sustain_ = false;
    bend_ = 0.0;
    lastNote_ = -1.0;
}

void Wavetable::readControls() {
    for (int o = 0; o < 2; ++o) {
        const int base = o == 0 ? kOsc1Table : kOsc2Table;
        c_.table[size_t(o)] = std::clamp(choice(base), 0, bank_.tableCount() - 1);
        c_.position[size_t(o)] = real(base + 1) * 0.01f;
        c_.offset[size_t(o)] =
            12.0 * std::round(real(base + 2)) + std::round(real(base + 3)) + real(base + 4) * 0.01;
        c_.level[size_t(o)] = real(base + 5) * 0.01f;
    }
    c_.sub = real(kSubLevel) * 0.01f;
    c_.noise = real(kNoiseLevel) * 0.01f;
    c_.unison = kUnisonCounts[std::clamp(choice(kUnison), 0, 5)];
    c_.unisonDetune = real(kUnisonDetune) * 0.01;
    c_.spread = real(kUnisonSpread) * 0.01;
    c_.filterType = choice(kFilterType);
    c_.cutoff = real(kCutoff);
    c_.resonance = real(kResonance) * 0.01;
    c_.drive = std::pow(10.0, real(kDrive) / 20.0);
    c_.keyTrack = real(kKeyTrack) * 0.01;
    c_.envPosition = real(kEnvPosition) * 0.01;
    c_.envCutoff = real(kEnvCutoff);
    c_.lfoShape = choice(kLfoShape);
    c_.lfoRate = real(kLfoRate);
    c_.lfoPosition = real(kLfoPosition) * 0.01;
    c_.lfoCutoff = real(kLfoCutoff);
    c_.lfoPitch = real(kLfoPitch) * 0.01;
    c_.velocity = real(kVelocity) * 0.01;
    c_.glideSeconds = real(kGlide) * 0.001;
    c_.gain = std::pow(10.0, real(kVolume) / 20.0);
    for (auto& v : voices_) {
        v.amp.set(sampleRate_, real(kAmpAttack), real(kAmpDecay), real(kAmpSustain) * 0.01,
                  real(kAmpRelease));
        v.mod.set(sampleRate_, real(kModAttack), real(kModDecay), real(kModSustain) * 0.01,
                  real(kModRelease));
    }
}

void Wavetable::noteOn(int note, double velocity) {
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
    if (target == nullptr) {
        // Released voices give way first, then the oldest.
        for (auto& v : voices_)
            if (target == nullptr ||
                std::pair(v.down, v.age) < std::pair(target->down, target->age))
                target = &v;
    }
    auto& v = *target;
    const bool fresh = !v.active;
    v.active = v.down = true;
    v.sustained = false;
    v.note = note;
    v.age = ++clock_;
    v.velocity = velocity;
    v.glideFrom = lastNote_ >= 0.0 && c_.glideSeconds > 0.0 ? lastNote_ : note;
    v.glideLeft = lastNote_ >= 0.0 && c_.glideSeconds > 0.0 ? 1.0 : 0.0;
    v.pitch = note;
    lastNote_ = note;
    if (fresh) {
        // Unison copies start at scattered phases so they don't sum into one loud click.
        for (auto& osc : v.phase)
            for (int u = 0; u < kMaxUnison; ++u)
                osc[size_t(u)] = c_.unison > 1 ? random_.nextDouble() : 0.0;
        v.subPhase = 0.0;
        v.lfoPhase = 0.0;
        for (auto& f : v.filter)
            f.reset();
    }
    v.amp.gate(true);
    v.mod.gate(true);
}

void Wavetable::noteOff(int note) {
    for (auto& v : voices_)
        if (v.active && v.down && v.note == note) {
            v.down = false;
            if (sustain_) {
                v.sustained = true;
            } else {
                v.amp.gate(false);
                v.mod.gate(false);
            }
        }
}

void Wavetable::handleMidi(const sdk::MidiEvent& event) {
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
                    if (v.sustained) {
                        v.sustained = false;
                        v.amp.gate(false);
                        v.mod.gate(false);
                    }
        } else if (cc == 120) {
            for (auto& v : voices_)
                v.active = false;
        } else if (cc == 123) {
            for (auto& v : voices_)
                if (v.active && v.down)
                    noteOff(v.note);
        }
    } else if (event.isChannelMessage() && (event.status() & 0xF0) == 0xE0) {
        const int value = event.data1() | (event.data2() << 7);
        bend_ = (value - 8192) / 8192.0 * 2.0;
    }
}

double Wavetable::lfo(Voice& v, double step) {
    const double before = v.lfoPhase;
    v.lfoPhase += step;
    if (v.lfoPhase >= 1.0) {
        v.lfoPhase -= std::floor(v.lfoPhase);
        v.lfoHeld = random_.nextDouble() * 2.0 - 1.0;
    }
    const double x = before;
    switch (c_.lfoShape) {
        case 1:
            return tri(std::fmod(x + 0.25, 1.0));
        case 2:
            return saw(x);
        case 3:
            return square(x);
        case 4:
            return v.lfoHeld;
        default:
            return std::sin(kTwoPi * x);
    }
}

void Wavetable::render(float* const* out, int channels, int start, int n) {
    const double nyquistShare = 0.45 * sampleRate_;
    const int units = c_.unison;
    const double unitGain = 1.0 / std::sqrt(static_cast<double>(units));
    std::array<double, kMaxUnison> detune{}, panL{}, panR{};
    std::array<std::array<double, kMaxUnison>, 2> inc{};
    for (int u = 0; u < units; ++u) {
        const double spread = units > 1 ? 2.0 * u / (units - 1) - 1.0 : 0.0;
        detune[size_t(u)] = spread * c_.unisonDetune;
        const double pan = 0.5 + 0.5 * spread * c_.spread;
        panL[size_t(u)] = std::cos(pan * std::numbers::pi / 2.0) * std::numbers::sqrt2;
        panR[size_t(u)] = std::sin(pan * std::numbers::pi / 2.0) * std::numbers::sqrt2;
    }
    const double driveNorm = 1.0 / std::sqrt(c_.drive);
    const double glideStep = c_.glideSeconds > 0.0 ? 1.0 / (c_.glideSeconds * sampleRate_) : 1.0;

    for (auto& v : voices_) {
        if (!v.active)
            continue;
        for (int i0 = 0; i0 < n; i0 += kControlBlock) {
            const int len = std::min(kControlBlock, n - i0);
            // Control rate: pitch, positions, cutoff.
            const double lfoValue = lfo(v, c_.lfoRate * len / sampleRate_);
            const double modEnv = v.mod.level;
            if (v.glideLeft > 0.0)
                v.glideLeft = std::max(0.0, v.glideLeft - glideStep * len);
            const double note =
                v.note + (v.glideFrom - v.note) * v.glideLeft + bend_ + lfoValue * c_.lfoPitch;
            std::array<double, 2> baseInc{};
            std::array<float, 2> position{};
            std::array<int, 2> level{};
            for (int o = 0; o < 2; ++o) {
                const double hz = noteHz(note + c_.offset[size_t(o)]);
                baseInc[size_t(o)] = hz / sampleRate_;
                const double maxDetune = std::exp2(c_.unisonDetune / 12.0);
                level[size_t(o)] = WavetableBank::levelFor(nyquistShare / (hz * maxDetune));
                position[size_t(o)] = static_cast<float>(std::clamp(
                    c_.position[size_t(o)] + c_.envPosition * modEnv + c_.lfoPosition * lfoValue,
                    0.0, 1.0));
            }
            const double subInc = noteHz(note - 12.0) / sampleRate_;
            const double cutoff =
                c_.cutoff * std::exp2((v.note - 60.0) / 12.0 * c_.keyTrack + c_.envCutoff * modEnv +
                                      c_.lfoCutoff * lfoValue);
            for (int o = 0; o < 2; ++o)
                for (int u = 0; u < units; ++u)
                    inc[size_t(o)][size_t(u)] =
                        baseInc[size_t(o)] * std::exp2(detune[size_t(u)] / 12.0);
            for (auto& f : v.filter)
                f.set(cutoff, c_.resonance, sampleRate_);
            const double velocityGain = 1.0 - c_.velocity * (1.0 - v.velocity);

            for (int i = 0; i < len; ++i) {
                double l = 0.0, r = 0.0;
                for (int o = 0; o < 2; ++o) {
                    const float oscLevel = c_.level[size_t(o)];
                    if (oscLevel <= 0.0f)
                        continue;
                    for (int u = 0; u < units; ++u) {
                        auto& ph = v.phase[size_t(o)][size_t(u)];
                        ph += inc[size_t(o)][size_t(u)];
                        ph -= std::floor(ph);
                        const double s = bank_.read(c_.table[size_t(o)], position[size_t(o)],
                                                    level[size_t(o)], ph) *
                                         oscLevel * unitGain;
                        l += s * panL[size_t(u)];
                        r += s * panR[size_t(u)];
                    }
                }
                v.subPhase += subInc;
                v.subPhase -= std::floor(v.subPhase);
                const double mono = c_.sub * std::sin(kTwoPi * v.subPhase) +
                                    c_.noise * (random_.nextDouble() * 2.0 - 1.0);
                l += mono;
                r += mono;
                if (c_.drive > 1.0) {
                    l = std::tanh(l * c_.drive) * driveNorm;
                    r = std::tanh(r * c_.drive) * driveNorm;
                }
                l = v.filter[0].process(l, c_.filterType);
                r = v.filter[1].process(r, c_.filterType);
                const double amp = v.amp.next() * velocityGain * c_.gain * 0.25;
                v.mod.next();
                const int at = start + i0 + i;
                out[0][at] += static_cast<float>(l * amp);
                if (channels > 1)
                    out[1][at] += static_cast<float>(r * amp);
            }
        }
        if (v.amp.idle())
            v.active = false;
    }
}

void Wavetable::process(sdk::ProcessContext& context) {
    float* const* out = context.audio.channels();
    const int channels = std::min(context.audio.numChannels(), 2);
    const int numSamples = context.numSamples();
    for (int c = 0; c < context.audio.numChannels(); ++c)
        std::fill_n(out[c], numSamples, 0.0f);
    if (channels < 1)
        return;
    readControls();

    int pos = 0;
    if (context.midiIn != nullptr) {
        if (context.midiIn->isAllNotesOff()) {
            sustain_ = false;
            for (auto& v : voices_)
                if (v.active) {
                    v.down = v.sustained = false;
                    v.amp.gate(false);
                    v.mod.gate(false);
                }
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
}

}  // namespace magda::devices::synth
