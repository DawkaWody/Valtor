// The usual gate design with a level detector, hysteresis, hold and separate
// attack and release, as described in U. Zoelzer (ed.), "DAFX: Digital Audio
// Effects", 2nd edition, chapter 4, "Nonlinear processing". No code was adapted.

#include "engine/units/dynamics/NoiseGateUnit.h"

#include "engine/dsp/Decibels.h"
#include "engine/dsp/Denormals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 3> tags{"clean", "tight", "noise reduction"};

constexpr std::array parameters{
    ParameterDescription{
        .id = "threshold",
        .name = "Threshold",
        .unitOfMeasure = "dB",
        .minimum = -90.0F,
        .maximum = -10.0F,
        .defaultValue = -60.0F,
    },
    ParameterDescription{
        .id = "release",
        .name = "Release",
        .unitOfMeasure = "ms",
        .minimum = 10.0F,
        .maximum = 1000.0F,
        .defaultValue = 150.0F,
        .scale = ParameterScale::logarithmic,
    },
};

constexpr UnitDescription gateDescription{
    .id = "dynamics.noiseGate",
    .name = "Noise Gate",
    .category = UnitCategory::dynamics,
    .soundHint = "Removes hum and hiss between notes. Works best before the amp.",
    .circuitHint = "A studio-style gate with separate opening and closing levels.",
    .tags = tags,
    .parameters = parameters,
};

/// The gate closes this far below the level that opens it.
constexpr float hysteresisDb = 6.0F;
/// Longer than one cycle of a bass guitar's low B (31 Hz), so that the gate
/// doesn't follow single waves.
constexpr double holdSeconds = 0.05;
/// Short enough to keep the pick attack, long enough not to click.
constexpr double attackSeconds = 0.0005;
/// The release time is the time to fall this far.
constexpr double releaseRangeDb = 60.0;
constexpr float closedGain = 1e-5F;
constexpr float fullyOpenGain = 0.9999F;
/// Sound below this is an offset of the audio interface, not a note.
constexpr double offsetFrequency = 10.0;

} // namespace

NoiseGateUnit::NoiseGateUnit() {
    setParameter(Parameter::threshold, parameters[Parameter::threshold].defaultValue);
    setParameter(Parameter::release, parameters[Parameter::release].defaultValue);
}

const UnitDescription& NoiseGateUnit::staticDescription() noexcept {
    return gateDescription;
}

const UnitDescription& NoiseGateUnit::description() const noexcept {
    return gateDescription;
}

void NoiseGateUnit::prepare(const ProcessSpec& spec) {
    sampleRate = spec.sampleRate;
    attackAmount = static_cast<float>(1.0 - std::exp(-1.0 / (attackSeconds * sampleRate)));
    offsetAmount = 1.0 - std::exp(-2.0 * std::numbers::pi * offsetFrequency / sampleRate);
    holdLength = static_cast<int>(holdSeconds * sampleRate);
    updateReleaseFactor();
    offsets.resize(static_cast<std::size_t>(spec.numChannels));
    reset();
}

void NoiseGateUnit::reset() noexcept {
    isOpen = false;
    holdSamplesLeft = 0;
    gain = 0.0F;
    std::ranges::fill(offsets, 0.0);
}

void NoiseGateUnit::setParameter(int index, float value) noexcept {
    if (index == Parameter::threshold) {
        const auto& range = parameters[Parameter::threshold];
        const float openDb = std::clamp(value, range.minimum, range.maximum);
        openLevel = decibelsToGain(openDb);
        closeLevel = decibelsToGain(openDb - hysteresisDb);
    } else if (index == Parameter::release) {
        const auto& range = parameters[Parameter::release];
        releaseMs = std::clamp(value, range.minimum, range.maximum);
        updateReleaseFactor();
    }
}

void NoiseGateUnit::process(AudioBlock block) noexcept {
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        updateState(detectLevel(block, sample));
        updateGain();
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            block.channel(channel)[sample] *= gain;
        }
    }

    // Channels that are missing now start like the first one if they appear later.
    for (std::size_t channel = 0; channel < offsets.size(); ++channel) {
        const bool isPlaying = channel < static_cast<std::size_t>(block.numChannels());
        offsets[channel] = withoutDenormals(offsets[isPlaying ? channel : 0]);
    }
}

float NoiseGateUnit::detectLevel(AudioBlock block, std::size_t sample) noexcept {
    double level = 0.0;
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        const double input = block.channel(channel)[sample];
        double& offset = offsets[static_cast<std::size_t>(channel)];
        offset += offsetAmount * (input - offset);
        level = std::max(level, std::abs(input - offset));
    }
    return static_cast<float>(level);
}

void NoiseGateUnit::updateState(float level) noexcept {
    if (level > (isOpen ? closeLevel : openLevel)) {
        isOpen = true;
        holdSamplesLeft = holdLength;
    } else if (holdSamplesLeft > 0) {
        --holdSamplesLeft;
    } else {
        isOpen = false;
    }
}

void NoiseGateUnit::updateGain() noexcept {
    if (isOpen) {
        gain += attackAmount * (1.0F - gain);
        gain = gain > fullyOpenGain ? 1.0F : gain;
    } else {
        gain *= releaseFactor;
        gain = gain < closedGain ? 0.0F : gain;
    }
}

void NoiseGateUnit::updateReleaseFactor() noexcept {
    const double releaseSamples = releaseMs * 0.001 * sampleRate;
    releaseFactor = static_cast<float>(std::pow(10.0, -releaseRangeDb / 20.0 / releaseSamples));
}

} // namespace valtor::engine
