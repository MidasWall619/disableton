// SPDX-FileCopyrightText: Disableton
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devices/synth/SynthCommon.hpp"

#include <cctype>

namespace magda::devices::synth {

namespace {

std::string slug(std::string name) {
    for (auto& c : name)
        c = c == ' ' ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return name;
}

}  // namespace

sdk::ParameterDescriptor number(std::string name, std::string unit, float lo, float hi, float def,
                                sdk::ParameterScale scale, float anchor) {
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

Instrument::Instrument(std::string pluginId, std::string name,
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

sdk::ParameterDescriptor Instrument::parameterDescriptor(int slot) const {
    return slot >= 0 && slot < parameterCount() ? descriptors_[static_cast<size_t>(slot)]
                                                : sdk::ParameterDescriptor{};
}

float Instrument::parameterValue(int slot) const {
    return slot >= 0 && slot < parameterCount()
               ? values_[static_cast<size_t>(slot)].load(std::memory_order_relaxed)
               : 0.0f;
}

void Instrument::setParameterValue(int slot, float normalized) {
    if (slot >= 0 && slot < parameterCount())
        values_[static_cast<size_t>(slot)].store(std::clamp(normalized, 0.0f, 1.0f),
                                                 std::memory_order_relaxed);
}

float Instrument::real(int slot) const {
    return sdk::normalizedToReal(parameterValue(slot), domains_[static_cast<size_t>(slot)]);
}

int Instrument::choice(int slot) const {
    return static_cast<int>(std::lround(real(slot)));
}

sdk::DeviceProperties Instrument::instrumentProperties() const {
    return {.pluginId = pluginId_,
            .name = name_,
            .shortName = name_,
            .takesMidiInput = true,
            .takesAudioInput = false,
            .isSynth = true,
            .producesAudioWithoutInput = true,
            .outputChannelCount = 2};
}

void Adsr::set(double sampleRate, double attackMs, double decayMs, double sustainLevel,
               double releaseMs) {
    const auto coef = [sampleRate](double ms) {
        // Falls to about -60 dB over the time given.
        return std::exp(-6.9 / (std::max(0.1, ms) * 0.001 * sampleRate));
    };
    attackStep = 1.0 / (std::max(0.1, attackMs) * 0.001 * sampleRate);
    decayCoef = coef(decayMs);
    sustain = std::clamp(sustainLevel, 0.0, 1.0);
    releaseCoef = coef(releaseMs);
}

}  // namespace magda::devices::synth
