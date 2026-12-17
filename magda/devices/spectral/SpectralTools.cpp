// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/spectral/SpectralTools.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <tuple>

namespace magda::devices::spectral {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr int kOverlap = 4;

std::string slug(std::string name) {
    for (auto& c : name)
        c = c == ' ' ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return name;
}

sdk::ParameterDescriptor number(std::string name, std::string unit, float lo, float hi, float def,
                                sdk::ParameterScale scale = sdk::ParameterScale::Linear,
                                float anchor = 0.0f) {
    sdk::ParameterDescriptor d;
    d.name = std::move(name);
    d.unit = std::move(unit);
    d.minValue = lo;
    d.maxValue = hi;
    d.defaultValue = def;
    d.scale = scale;
    d.scaleAnchor = anchor;
    return d;
}

sdk::ParameterDescriptor menu(std::string name, const std::vector<std::string>& labels, int def) {
    sdk::ParameterDescriptor d;
    d.name = std::move(name);
    d.scale = sdk::ParameterScale::Discrete;
    d.choices = sdk::choicesFromLabels(labels);
    d.minValue = 0.0f;
    d.maxValue = static_cast<float>(labels.size() - 1);
    d.defaultValue = static_cast<float>(def);
    return d;
}

/// The wet and dry gains for Mix (0..100 %) and Output (dB).
std::pair<float, float> mixGains(float mixPercent, float outputDb) {
    const float mix = std::clamp(mixPercent * 0.01f, 0.0f, 1.0f);
    const float gain = std::pow(10.0f, outputDb / 20.0f);
    return {mix * gain, (1.0f - mix) * gain};
}

}  // namespace

// ---------------------------------------------------------------------------------------------

SpectralTool::SpectralTool(std::string pluginId, std::string name,
                           std::vector<sdk::ParameterDescriptor> params)
    : pluginId_(std::move(pluginId)),
      name_(std::move(name)),
      descriptors_(std::move(params)),
      values_(descriptors_.size()) {
    for (size_t i = 0; i < descriptors_.size(); ++i) {
        auto& d = descriptors_[i];
        d.index = static_cast<int>(i);
        d.stableId = pluginId_ + "_" + slug(d.name);
        domains_.push_back(sdk::domainOf(d));
        values_[i].store(sdk::realToNormalized(d.defaultValue, domains_[i]),
                         std::memory_order_relaxed);
    }
}

sdk::ParameterDescriptor SpectralTool::parameterDescriptor(int slot) const {
    return slot >= 0 && slot < parameterCount() ? descriptors_[static_cast<size_t>(slot)]
                                                : sdk::ParameterDescriptor{};
}

float SpectralTool::parameterValue(int slot) const {
    return slot >= 0 && slot < parameterCount()
               ? values_[static_cast<size_t>(slot)].load(std::memory_order_relaxed)
               : 0.0f;
}

void SpectralTool::setParameterValue(int slot, float normalized) {
    if (slot >= 0 && slot < parameterCount())
        values_[static_cast<size_t>(slot)].store(std::clamp(normalized, 0.0f, 1.0f),
                                                 std::memory_order_relaxed);
}

float SpectralTool::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domains_[static_cast<size_t>(slot)]);
}

int SpectralTool::choice(int slot) const {
    return static_cast<int>(std::lround(real(slot)));
}

// ---------------------------------------------------------------------------------------------

Freeze::Freeze()
    : SpectralTool(xmlTypeName, "Freeze",
                   {menu("Freeze", {"Off", "On"}, 0), number("Blur", "%", 0.0f, 100.0f, 0.0f),
                    number("Mix", "%", 0.0f, 100.0f, 100.0f),
                    number("Output", "dB", -24.0f, 12.0f, 0.0f)}) {}

sdk::DeviceProperties Freeze::properties() const {
    return {.pluginId = pluginId_,
            .name = name_,
            .shortName = name_,
            .producesAudioWithoutInput = true};
}

void Freeze::prepare(const sdk::PrepareContext& context) {
    sampleRate_ = context.sampleRate > 0.0 ? context.sampleRate : 48000.0;
    stft_.prepare(sampleRate_ > 50000.0 ? 4096 : 2048, kOverlap, kMaxChannels);
    for (auto& held : held_)
        held.assign(static_cast<size_t>(stft_.bins()), 0.0f);
    dry_.assign(static_cast<size_t>(std::max(1, context.maximumBlockSize)), 0.0f);
    reset();
}

void Freeze::reset() {
    stft_.reset();
    for (auto& held : held_)
        std::fill(held.begin(), held.end(), 0.0f);
    std::tie(wetGain_, dryGain_) = mixGains(real(kMix), real(kOutput));
}

void Freeze::processFrame(int channel, float* spectrum, bool frozen, float blur) {
    auto& held = held_[static_cast<size_t>(channel)];
    const int bins = stft_.bins();
    // Blur 100 % takes about four seconds to follow; frames come every hop.
    const float follow =
        blur > 0.0f ? 1.0f - std::exp(-static_cast<float>(stft_.hopSize()) /
                                      (static_cast<float>(sampleRate_) * 4.0f * blur * blur))
                    : 1.0f;
    for (int b = 0; b < bins; ++b) {
        float& re = spectrum[2 * b];
        float& im = spectrum[2 * b + 1];
        const float magnitude = std::sqrt(re * re + im * im);
        auto& keep = held[static_cast<size_t>(b)];
        if (!frozen)
            keep += follow * (magnitude - keep);
        if (frozen || blur > 0.0f) {
            // New phases every frame: the held level rings on instead of repeating one grain.
            const float phase = 2.0f * kPi * random_.nextFloat();
            const float level = keep / stft_.incoherentGain();
            re = level * std::cos(phase);
            im = level * std::sin(phase);
        }
    }
}

void Freeze::process(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), kMaxChannels);
    if (numSamples <= 0 || stft_.fftSize() == 0)
        return;
    const bool frozen = choice(kFreeze) == 1;
    const float blur = real(kBlur) * 0.01f;
    const auto [wetTarget, dryTarget] = mixGains(real(kMix), real(kOutput));
    const float wetStep = (wetTarget - wetGain_) / static_cast<float>(numSamples);
    const float dryStep = (dryTarget - dryGain_) / static_cast<float>(numSamples);

    if (static_cast<size_t>(numSamples) > dry_.size())
        dry_.resize(static_cast<size_t>(numSamples));  // a host past its maximum
    for (int c = 0; c < channels; ++c) {
        float* samples = context.audio.channel(c);
        stft_.process(
            c, samples, samples, dry_.data(), numSamples,
            [&](int channel, float* spectrum) { processFrame(channel, spectrum, frozen, blur); });
        for (int i = 0; i < numSamples; ++i) {
            const auto t = static_cast<float>(i);
            samples[i] = samples[i] * (wetGain_ + wetStep * t) +
                         dry_[static_cast<size_t>(i)] * (dryGain_ + dryStep * t);
        }
    }
    wetGain_ = wetTarget;
    dryGain_ = dryTarget;
}

// ---------------------------------------------------------------------------------------------

Vocoder::Vocoder()
    : SpectralTool(
          xmlTypeName, "Vocoder",
          {menu("Carrier", {"Sidechain", "Noise", "Buzz"}, 2),
           number("Pitch", "st", -24.0f, 24.0f, 0.0f), number("Bands", "", 4.0f, 40.0f, 20.0f),
           number("Low", "Hz", 40.0f, 1000.0f, 80.0f, sdk::ParameterScale::Logarithmic, 200.0f),
           number("High", "Hz", 2000.0f, 18000.0f, 12000.0f, sdk::ParameterScale::Logarithmic,
                  8000.0f),
           number("Formant", "st", -12.0f, 12.0f, 0.0f),
           number("Attack", "ms", 1.0f, 100.0f, 5.0f, sdk::ParameterScale::Logarithmic, 10.0f),
           number("Release", "ms", 10.0f, 1000.0f, 80.0f, sdk::ParameterScale::Logarithmic, 100.0f),
           number("Unvoiced", "%", 0.0f, 100.0f, 20.0f), number("Mix", "%", 0.0f, 100.0f, 100.0f),
           number("Output", "dB", -24.0f, 12.0f, 0.0f)}) {}

sdk::DeviceProperties Vocoder::properties() const {
    return {.pluginId = pluginId_,
            .name = name_,
            .shortName = name_,
            .sidechain = sdk::monoAudioSidechain};
}

void Vocoder::prepare(const sdk::PrepareContext& context) {
    sampleRate_ = context.sampleRate > 0.0 ? context.sampleRate : 48000.0;
    const int fftSize = sampleRate_ > 50000.0 ? 2048 : 1024;
    voice_.prepare(fftSize, kOverlap, kMaxChannels);
    carrier_.prepare(fftSize, kOverlap, kMaxChannels);
    for (auto& spectrum : carrierSpectrum_)
        spectrum.assign(static_cast<size_t>(2 * voice_.bins()), 0.0f);
    bandOfBin_.assign(static_cast<size_t>(voice_.bins()), -1);
    const auto block = static_cast<size_t>(std::max(1, context.maximumBlockSize));
    carrierScratch_.assign(block, 0.0f);
    carrierOut_.assign(block, 0.0f);
    dry_.assign(block, 0.0f);
    bandCount_ = 0;
    reset();
}

void Vocoder::reset() {
    voice_.reset();
    carrier_.reset();
    for (auto& e : envelope_)
        e.fill(0.0f);
    buzzPhase_.fill(0.0);
    std::tie(wetGain_, dryGain_) = mixGains(real(kMix), real(kOutput));
}

void Vocoder::layoutBands(int bands, float lowHz, float highHz) {
    if (bands == bandCount_ && lowHz == laidLow_ && highHz == laidHigh_)
        return;
    bandCount_ = bands;
    laidLow_ = lowHz;
    laidHigh_ = highHz;
    const double binHz = sampleRate_ / voice_.fftSize();
    const double ratio = static_cast<double>(highHz) / lowHz;
    for (int b = 0; b < voice_.bins(); ++b) {
        const double hz = b * binHz;
        int band = -1;
        if (hz >= lowHz && hz < highHz)
            band = std::clamp(static_cast<int>(std::log(hz / lowHz) / std::log(ratio) * bands), 0,
                              bands - 1);
        bandOfBin_[static_cast<size_t>(b)] = band;
    }
}

void Vocoder::processFrame(int channel, float* spectrum) {
    const int bins = voice_.bins();
    const auto& carrier = carrierSpectrum_[static_cast<size_t>(channel)];
    voiceBand_.fill(0.0f);
    carrierBand_.fill(0.0f);
    std::array<int, kMaxBands> counts{};
    for (int b = 0; b < bins; ++b) {
        const int band = bandOfBin_[static_cast<size_t>(b)];
        if (band < 0)
            continue;
        const float vr = spectrum[2 * b], vi = spectrum[2 * b + 1];
        const float cr = carrier[static_cast<size_t>(2 * b)];
        const float ci = carrier[static_cast<size_t>(2 * b + 1)];
        voiceBand_[static_cast<size_t>(band)] += vr * vr + vi * vi;
        carrierBand_[static_cast<size_t>(band)] += cr * cr + ci * ci;
        ++counts[static_cast<size_t>(band)];
    }
    auto& envelope = envelope_[static_cast<size_t>(channel)];
    for (int band = 0; band < bandCount_; ++band) {
        const auto n = static_cast<float>(std::max(1, counts[static_cast<size_t>(band)]));
        // Formant: each band takes the voice's level from the band Formant away.
        const float source = std::clamp(static_cast<float>(band) / formantRatio_, 0.0f,
                                        static_cast<float>(bandCount_ - 1));
        const int lo = static_cast<int>(source);
        const int hi = std::min(lo + 1, bandCount_ - 1);
        const float t = source - static_cast<float>(lo);
        const float voice = std::sqrt(((1.0f - t) * voiceBand_[static_cast<size_t>(lo)] +
                                       t * voiceBand_[static_cast<size_t>(hi)]) /
                                      n);
        auto& e = envelope[static_cast<size_t>(band)];
        e += (voice > e ? attackCoef_ : releaseCoef_) * (voice - e);
        const float carrierLevel = std::sqrt(carrierBand_[static_cast<size_t>(band)] / n);
        voiceBand_[static_cast<size_t>(band)] = e / (carrierLevel + 1.0e-4f);
    }
    for (int b = 0; b < bins; ++b) {
        const int band = bandOfBin_[static_cast<size_t>(b)];
        const float gain =
            band >= 0 ? std::min(voiceBand_[static_cast<size_t>(band)], 1000.0f) : 0.0f;
        spectrum[2 * b] = carrier[static_cast<size_t>(2 * b)] * gain;
        spectrum[2 * b + 1] = carrier[static_cast<size_t>(2 * b + 1)] * gain;
    }
}

void Vocoder::process(sdk::ProcessContext& context) {
    const int numSamples = context.numSamples();
    const int channels = std::min(context.audio.numChannels(), kMaxChannels);
    if (numSamples <= 0 || voice_.fftSize() == 0)
        return;
    if (static_cast<size_t>(numSamples) > carrierScratch_.size()) {
        carrierScratch_.resize(static_cast<size_t>(numSamples));  // a host past its maximum
        carrierOut_.resize(static_cast<size_t>(numSamples));
        dry_.resize(static_cast<size_t>(numSamples));
    }

    const auto carrierKind = static_cast<Carrier>(choice(kCarrier));
    const float buzzHz = 110.0f * std::exp2(real(kPitch) / 12.0f);
    const float unvoiced = real(kUnvoiced) * 0.01f;
    const auto bands = std::clamp(static_cast<int>(std::lround(real(kBands))), 4, kMaxBands);
    layoutBands(bands, real(kLow), std::max(real(kHigh), real(kLow) * 2.0f));
    formantRatio_ = std::exp2(real(kFormant) / 12.0f * 2.0f);
    const float frameRate = static_cast<float>(sampleRate_) / voice_.hopSize();
    attackCoef_ = 1.0f - std::exp(-1.0f / (real(kAttack) * 0.001f * frameRate));
    releaseCoef_ = 1.0f - std::exp(-1.0f / (real(kRelease) * 0.001f * frameRate));
    const auto [wetTarget, dryTarget] = mixGains(real(kMix), real(kOutput));
    const float wetStep = (wetTarget - wetGain_) / static_cast<float>(numSamples);
    const float dryStep = (dryTarget - dryGain_) / static_cast<float>(numSamples);
    const bool keyed = context.sidechain && context.sidechain->numChannels() > 0;

    for (int c = 0; c < channels; ++c) {
        // The carrier, sample by sample.
        auto& phase = buzzPhase_[static_cast<size_t>(c)];
        for (int i = 0; i < numSamples; ++i) {
            float x = 0.0f;
            switch (carrierKind) {
                case Carrier::Sidechain:
                    x = keyed ? context.sidechain->channel(
                                    std::min(c, context.sidechain->numChannels() - 1))[i]
                              : 0.0f;
                    break;
                case Carrier::Noise:
                    x = 0.5f * (2.0f * random_.nextFloat() - 1.0f);
                    break;
                case Carrier::Buzz:
                    x = 0.5f * static_cast<float>(2.0 * phase - 1.0);
                    phase += buzzHz / sampleRate_;
                    phase -= std::floor(phase);
                    break;
            }
            x += unvoiced * 0.25f * (2.0f * random_.nextFloat() - 1.0f);
            carrierScratch_[static_cast<size_t>(i)] = x;
        }

        // Carrier and voice step together, a sample at a time, so their frames line up.
        float* samples = context.audio.channel(c);
        for (int i = 0; i < numSamples; ++i) {
            carrier_.process(c, &carrierScratch_[static_cast<size_t>(i)],
                             &carrierOut_[static_cast<size_t>(i)], nullptr, 1,
                             [this](int channel, float* spectrum) {
                                 auto& keep = carrierSpectrum_[static_cast<size_t>(channel)];
                                 std::copy(spectrum, spectrum + keep.size(), keep.begin());
                             });
            voice_.process(
                c, samples + i, samples + i, &dry_[static_cast<size_t>(i)], 1,
                [this](int channel, float* spectrum) { processFrame(channel, spectrum); });
        }
        for (int i = 0; i < numSamples; ++i) {
            const auto t = static_cast<float>(i);
            samples[i] = samples[i] * (wetGain_ + wetStep * t) +
                         dry_[static_cast<size_t>(i)] * (dryGain_ + dryStep * t);
        }
    }
    wetGain_ = wetTarget;
    dryGain_ = dryTarget;
}

}  // namespace magda::devices::spectral
