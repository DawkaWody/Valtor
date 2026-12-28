// A simplified model of the compressor pedals built around a transconductance
// amplifier (OTA).
//
// A simulation of the classic circuit at https://cushychicken.github.io ("LTspice"
// series) shows how it works: a rectifier drives a timing capacitor, and its slow
// recovery lets the gain rise again within about half a second. Quiet notes get a
// lot of gain, loud ones almost none.
//
// The gain is calculated from the input in decibels, with a soft knee and smoothing
// after the curve, as D. Giannoulis, M. Massberg and J. D. Reiss describe in "Digital
// Dynamic Range Compressor Design - A Tutorial and Analysis" (J. Audio Eng. Soc. 60,
// 2012). The circuit measures its own output instead, which mostly affects how the
// times depend on the level. No code was adapted.
//
// The ratio, thresholds, automatic make-up gain and times are our own estimates.
// The fading of the boost for very quiet sound isn't part of the circuit, which is
// known for its hiss.

#include "engine/units/dynamics/PedalCompressorUnit.h"

#include "engine/dsp/Decibels.h"
#include "engine/dsp/Denormals.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 4> tags{"clean", "sustain", "country", "funk"};

constexpr std::array parameters{
    ParameterDescription{
        .id = "sustain",
        .name = "Sustain",
        .unitOfMeasure = "",
        .minimum = 0.0F,
        .maximum = 10.0F,
        .defaultValue = 5.0F,
    },
    ParameterDescription{
        .id = "attack",
        .name = "Attack",
        .unitOfMeasure = "ms",
        .minimum = 1.0F,
        .maximum = 50.0F,
        .defaultValue = 8.0F,
        .scale = ParameterScale::logarithmic,
    },
    ParameterDescription{
        .id = "level",
        .name = "Level",
        .unitOfMeasure = "dB",
        .minimum = -12.0F,
        .maximum = 12.0F,
        .defaultValue = 0.0F,
    },
};

constexpr UnitDescription compressorDescription{
    .id = "dynamics.pedalCompressor",
    .name = "Pedal Compressor",
    .category = UnitCategory::dynamics,
    .soundHint = "Even, snappy notes that ring longer. A slower attack lets more of the pick "
                 "through. Works best before the amp.",
    .circuitHint = "Based on 1970s compressor pedals with a transconductance amplifier chip.",
    .tags = tags,
    .parameters = parameters,
};

constexpr float highestThresholdDb = -14.0F;
constexpr float thresholdDbPerSustain = -2.6F;
constexpr float ratio = 8.0F;
constexpr float kneeDb = 12.0F;
/// The peak level of normal playing. It is equally loud at every sustain setting.
constexpr float referenceDb = -16.0F;

/// The boost of quiet sound fades out between these levels, so that hiss and hum
/// stay as quiet as without the pedal.
constexpr float fullBoostDb = -55.0F;
constexpr float noBoostDb = -70.0F;

constexpr double releaseSeconds = 0.2;
/// Bridges the gaps between the peaks of the lowest notes.
constexpr double detectorSeconds = 0.04;
constexpr double thresholdRampSeconds = 0.05;
/// Below the low B of a bass guitar (31 Hz).
constexpr double detectorLowCutFrequency = 15.0;

/// How much a level above the threshold is turned down, with a soft knee.
float reductionDb(float inputDb, float thresholdDb) noexcept {
    constexpr float slope = 1.0F - 1.0F / ratio;
    const float excess = inputDb - thresholdDb;
    if (excess <= -0.5F * kneeDb) {
        return 0.0F;
    }
    if (excess >= 0.5F * kneeDb) {
        return slope * excess;
    }
    const float insideKnee = excess + 0.5F * kneeDb;
    return slope * insideKnee * insideKnee / (2.0F * kneeDb);
}

float shareForSeconds(double seconds, double sampleRate) noexcept {
    return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * sampleRate)));
}

} // namespace

PedalCompressorUnit::PedalCompressorUnit()
    : threshold(0.0F, thresholdRampSeconds) {
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        setParameter(static_cast<int>(i), parameters[i].defaultValue);
    }
}

const UnitDescription& PedalCompressorUnit::staticDescription() noexcept {
    return compressorDescription;
}

const UnitDescription& PedalCompressorUnit::description() const noexcept {
    return compressorDescription;
}

void PedalCompressorUnit::prepare(const ProcessSpec& spec) {
    sampleRate = spec.sampleRate;
    updateAttack();
    releaseShare = shareForSeconds(releaseSeconds, sampleRate);
    detectorDecay = 1.0F - shareForSeconds(detectorSeconds, sampleRate);
    detectorFilters.resize(static_cast<std::size_t>(spec.numChannels));
    for (auto& filter : detectorFilters) {
        filter.setCoefficients(
            BiquadCoefficients::highPass(sampleRate, detectorLowCutFrequency, 0.5)
        );
    }
    threshold.prepare(sampleRate);
    outputGain.prepare(sampleRate);
    reset();
}

void PedalCompressorUnit::reset() noexcept {
    for (auto& filter : detectorFilters) {
        filter.reset();
    }
    threshold.reset();
    outputGain.reset();
    peak = 0.0F;
    // Starts at the bypassed loudness, so that switching on during a note doesn't jump.
    gainDb = 0.0F;
}

void PedalCompressorUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float clamped = std::clamp(value, range.minimum, range.maximum);
    switch (index) {
    case Parameter::sustain:
        threshold.setTarget(highestThresholdDb + thresholdDbPerSustain * clamped);
        break;
    case Parameter::attack:
        attackMs = clamped;
        updateAttack();
        break;
    default:
        outputGain.setTarget(decibelsToGain(clamped));
        break;
    }
}

void PedalCompressorUnit::process(AudioBlock block) noexcept {
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        updateGain(detectLevelDb(block, sample), threshold.next());
        const float gain = decibelsToGain(gainDb) * outputGain.next();
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            block.channel(channel)[sample] *= gain;
        }
    }

    // Channels that are missing now start like the first one if they appear later.
    for (std::size_t channel = 0; channel < detectorFilters.size(); ++channel) {
        if (channel >= static_cast<std::size_t>(block.numChannels())) {
            detectorFilters[channel] = detectorFilters.front();
        }
        detectorFilters[channel].removeDenormals();
    }
    peak = withoutDenormals(peak);
}

float PedalCompressorUnit::detectLevelDb(AudioBlock block, std::size_t sample) noexcept {
    peak *= detectorDecay;
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        auto& filter = detectorFilters[static_cast<std::size_t>(channel)];
        const double filtered = filter.process(block.channel(channel)[sample]);
        peak = std::max(peak, static_cast<float>(std::abs(filtered)));
    }
    return gainToDecibels(peak);
}

void PedalCompressorUnit::updateGain(float inputDb, float thresholdDb) noexcept {
    const float makeUpDb = reductionDb(referenceDb, thresholdDb);
    const float boostShare =
        std::clamp((inputDb - noBoostDb) / (fullBoostDb - noBoostDb), 0.0F, 1.0F);
    const float targetDb = boostShare * makeUpDb - reductionDb(inputDb, thresholdDb);

    // Below the full boost, the gain falls because a note ends. That isn't an attack.
    const bool isAttack = targetDb < gainDb && boostShare == 1.0F;
    gainDb += (isAttack ? attackShare : releaseShare) * (targetDb - gainDb);
}

void PedalCompressorUnit::updateAttack() noexcept {
    attackShare = shareForSeconds(attackMs * 0.001, sampleRate);
}

} // namespace valtor::engine
