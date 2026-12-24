#include "engine/units/eq/ParametricEqUnit.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 3> tags{"clean", "precise", "tone shaping"};

constexpr ParameterDescription
frequencyKnob(std::string_view id, std::string_view name, float low, float high, float normal) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "Hz",
        .minimum = low,
        .maximum = high,
        .defaultValue = normal,
        .scale = ParameterScale::logarithmic,
    };
}

constexpr ParameterDescription gainKnob(std::string_view id, std::string_view name) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "dB",
        .minimum = -15.0F,
        .maximum = 15.0F,
        .defaultValue = 0.0F,
    };
}

constexpr ParameterDescription widthKnob(std::string_view id, std::string_view name) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "",
        .minimum = 0.3F,
        .maximum = 8.0F,
        .defaultValue = 1.0F,
        .scale = ParameterScale::logarithmic,
    };
}

// In the order of ParametricEqUnit::Parameter.
constexpr std::array parameters{
    frequencyKnob("lowFrequency", "Low Frequency", 40.0F, 400.0F, 100.0F),
    gainKnob("lowGain", "Low Gain"),
    frequencyKnob("lowMidFrequency", "Low Mid Frequency", 80.0F, 2000.0F, 400.0F),
    gainKnob("lowMidGain", "Low Mid Gain"),
    widthKnob("lowMidQ", "Low Mid Q"),
    frequencyKnob("highMidFrequency", "High Mid Frequency", 400.0F, 8000.0F, 2000.0F),
    gainKnob("highMidGain", "High Mid Gain"),
    widthKnob("highMidQ", "High Mid Q"),
    frequencyKnob("highFrequency", "High Frequency", 1500.0F, 12000.0F, 5000.0F),
    gainKnob("highGain", "High Gain"),
};

constexpr UnitDescription eqDescription{
    .id = "eq.parametric",
    .name = "Parametric EQ",
    .category = UnitCategory::eq,
    .soundHint = "Precise tone shaping: lift, cut or notch out any part of the sound.",
    .circuitHint = "A clean studio-style equaliser with two shelves and two tunable bands.",
    .tags = tags,
    .parameters = parameters,
};

constexpr double shelfQ = std::numbers::sqrt2 / 2.0;
/// Calculating filters is slow, so moving knobs do it only this often. The
/// samples in between use intermediate coefficients.
constexpr int updateInterval = 16;
constexpr double rampSeconds = 0.05;

float toSmoothedScale(const ParameterDescription& parameter, float value) noexcept {
    return parameter.scale == ParameterScale::logarithmic ? std::log(value) : value;
}

/// A filter between two others. Any mixture of stable second-order filters is
/// stable too, because their feedback values form a triangle without dents.
BiquadCoefficients
between(const BiquadCoefficients& from, const BiquadCoefficients& to, double amount) noexcept {
    return {
        .b0 = std::lerp(from.b0, to.b0, amount),
        .b1 = std::lerp(from.b1, to.b1, amount),
        .b2 = std::lerp(from.b2, to.b2, amount),
        .a1 = std::lerp(from.a1, to.a1, amount),
        .a2 = std::lerp(from.a2, to.a2, amount),
    };
}

} // namespace

ParametricEqUnit::ParametricEqUnit() {
    settings.reserve(parameters.size());
    for (const auto& parameter : parameters) {
        settings.emplace_back(toSmoothedScale(parameter, parameter.defaultValue), rampSeconds);
    }
}

const UnitDescription& ParametricEqUnit::staticDescription() noexcept {
    return eqDescription;
}

const UnitDescription& ParametricEqUnit::description() const noexcept {
    return eqDescription;
}

void ParametricEqUnit::prepare(const ProcessSpec& spec) {
    sampleRate = spec.sampleRate;
    for (auto& setting : settings) {
        setting.prepare(sampleRate / updateInterval);
    }
    filters.resize(static_cast<std::size_t>(spec.numChannels));
    reset();
}

void ParametricEqUnit::reset() noexcept {
    for (auto& setting : settings) {
        setting.reset();
    }
    for (auto& channelFilters : filters) {
        for (auto& filter : channelFilters) {
            filter.reset();
        }
    }
    samplesUntilUpdate = 0;
    isMoving = false;
    next = calculateCoefficients();
    useCoefficients(next);
}

void ParametricEqUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto position = static_cast<std::size_t>(index);
    const auto& parameter = parameters[position];
    const float clamped = std::clamp(value, parameter.minimum, parameter.maximum);
    settings[position].setTarget(toSmoothedScale(parameter, clamped));
}

void ParametricEqUnit::process(AudioBlock block) noexcept {
    int start = 0;
    while (start < block.numSamples()) {
        if (samplesUntilUpdate == 0) {
            moveSettings();
            samplesUntilUpdate = updateInterval;
        }
        const int length = std::min(samplesUntilUpdate, block.numSamples() - start);
        if (isMoving) {
            processMovingSection(block, start, length);
        } else {
            processSection(block, start, length);
        }
        samplesUntilUpdate -= length;
        start += length;
    }

    for (auto& channelFilters : filters) {
        for (auto& filter : channelFilters) {
            filter.removeDenormals();
        }
    }
    // Channels that are missing now continue from the first one if they appear later.
    for (auto channel = static_cast<std::size_t>(block.numChannels()); channel < filters.size();
         ++channel) {
        filters[channel] = filters.front();
    }
}

double ParametricEqUnit::smoothed(Parameter parameter) const noexcept {
    const auto position = static_cast<std::size_t>(parameter);
    const double value = settings[position].value();
    return parameters[position].scale == ParameterScale::logarithmic ? std::exp(value) : value;
}

ParametricEqUnit::BandCoefficients ParametricEqUnit::calculateCoefficients() const noexcept {
    return {
        BiquadCoefficients::lowShelf(sampleRate, smoothed(lowFrequency), shelfQ, smoothed(lowGain)),
        BiquadCoefficients::peak(
            sampleRate, smoothed(lowMidFrequency), smoothed(lowMidQ), smoothed(lowMidGain)
        ),
        BiquadCoefficients::peak(
            sampleRate, smoothed(highMidFrequency), smoothed(highMidQ), smoothed(highMidGain)
        ),
        BiquadCoefficients::highShelf(
            sampleRate, smoothed(highFrequency), shelfQ, smoothed(highGain)
        ),
    };
}

void ParametricEqUnit::moveSettings() noexcept {
    const bool wasMoving = isMoving;
    isMoving = false;
    for (auto& setting : settings) {
        if (setting.isRamping()) {
            static_cast<void>(setting.next());
            isMoving = true;
        }
    }
    if (isMoving) {
        current = next;
        next = calculateCoefficients();
    } else if (wasMoving) {
        useCoefficients(next);
    }
}

void ParametricEqUnit::useCoefficients(const BandCoefficients& coefficients) noexcept {
    for (auto& channelFilters : filters) {
        for (std::size_t band = 0; band < numBands; ++band) {
            channelFilters[band].setCoefficients(coefficients[band]);
        }
    }
}

void ParametricEqUnit::processMovingSection(AudioBlock block, int start, int length) noexcept {
    for (int offset = 0; offset < length; ++offset) {
        const int position = updateInterval - samplesUntilUpdate + offset;
        const double amount = static_cast<double>(position) / updateInterval;
        BandCoefficients intermediate;
        for (std::size_t band = 0; band < numBands; ++band) {
            intermediate[band] = between(current[band], next[band], amount);
        }
        useCoefficients(intermediate);
        processSection(block, start + offset, 1);
    }
}

void ParametricEqUnit::processSection(AudioBlock block, int start, int length) noexcept {
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        auto& channelFilters = filters[static_cast<std::size_t>(channel)];
        const auto samples = block.channel(channel).subspan(
            static_cast<std::size_t>(start), static_cast<std::size_t>(length)
        );
        for (float& sample : samples) {
            double value = sample;
            for (auto& filter : channelFilters) {
                value = filter.process(value);
            }
            sample = static_cast<float>(value);
        }
    }
}

} // namespace valtor::engine
