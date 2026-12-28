// A simplified model of the tremolo in 1960s tube amps with a neon lamp and a
// light-dependent resistor.
//
// P. Celi, "Amplifier Tremolo Technology White Paper" describes the circuit: a
// phase-shift oscillator with a mildly distorted sine wave drives the lamp, which
// is nearly either on or off. The resistor then pulls the signal down. The sound is
// loud for most of each cycle and drops only briefly, almost like a square wave.
// No code was adapted.
//
// The switching point of the lamp, the reaction times of the resistor and the
// range of the volume are our own estimates. The slight change of treble with the
// varying load isn't modelled.

#include "engine/units/modulation/OpticalTremoloUnit.h"

#include "engine/dsp/Denormals.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 4> tags{"vintage", "clean", "surf", "blues"};

constexpr std::array parameters{
    ParameterDescription{
        .id = "speed",
        .name = "Speed",
        .unitOfMeasure = "Hz",
        .minimum = 1.0F,
        .maximum = 10.0F,
        .defaultValue = 4.5F,
        .scale = ParameterScale::logarithmic,
    },
    ParameterDescription{
        .id = "intensity",
        .name = "Intensity",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 60.0F,
    },
};

constexpr UnitDescription tremoloDescription{
    .id = "modulation.opticalTremolo",
    .name = "Optical Tremolo",
    .category = UnitCategory::modulation,
    .soundHint = "Pulsing volume with a firm beat, from a gentle throb to a hard chop.",
    .circuitHint = "Based on 1960s American tube amps with a lamp and a light-sensitive resistor.",
    .tags = tags,
    .parameters = parameters,
};

/// At full intensity the volume drops by about 22 dB.
constexpr float maximumDrop = 0.92F;

/// The lamp lights up around this height of the wave, which goes from -1 to 1. It
/// is dark for about two thirds of the time.
constexpr double lampThreshold = 0.55;
/// The lamp goes from dark to bright within this part of the wave's height.
constexpr double lampRange = 0.5;
/// Cells react quickly to light and recover more slowly in the dark.
constexpr double brighteningSeconds = 0.004;
constexpr double darkeningSeconds = 0.01;

/// The part of a cycle with low volume, for keeping the average power. It grows
/// with the intensity, because the resistor then needs longer to let go. Fitted to
/// the average over all speeds.
constexpr float smallestQuietShare = 0.3F;
constexpr float quietShareGrowth = 0.2F;

/// From 0 for dark to 1 for bright.
double lampBrightness(double wave) noexcept {
    const double height = (wave - lampThreshold) / lampRange + 0.5;
    const double limited = std::clamp(height, 0.0, 1.0);
    return limited * limited * (3.0 - 2.0 * limited);
}

double shareForSeconds(double seconds, double sampleRate) noexcept {
    return 1.0 - std::exp(-1.0 / (seconds * sampleRate));
}

} // namespace

OpticalTremoloUnit::OpticalTremoloUnit() {
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        setParameter(static_cast<int>(i), parameters[i].defaultValue);
    }
}

const UnitDescription& OpticalTremoloUnit::staticDescription() noexcept {
    return tremoloDescription;
}

const UnitDescription& OpticalTremoloUnit::description() const noexcept {
    return tremoloDescription;
}

void OpticalTremoloUnit::prepare(const ProcessSpec& spec) {
    brighteningShare = shareForSeconds(brighteningSeconds, spec.sampleRate);
    darkeningShare = shareForSeconds(darkeningSeconds, spec.sampleRate);
    oscillator.prepare(spec.sampleRate);
    lowestGain.prepare(spec.sampleRate);
    reset();
}

void OpticalTremoloUnit::reset() noexcept {
    oscillator.reset();
    lowestGain.reset();
    conductance = 0.0;
}

void OpticalTremoloUnit::setParameter(int index, float value) noexcept {
    if (index == Parameter::speed) {
        const auto& range = parameters[Parameter::speed];
        oscillator.setRate(std::clamp(value, range.minimum, range.maximum));
    } else if (index == Parameter::intensity) {
        const auto& range = parameters[Parameter::intensity];
        const float percent = std::clamp(value, range.minimum, range.maximum);
        lowestGain.setTarget(1.0F - maximumDrop * percent / 100.0F);
    }
}

void OpticalTremoloUnit::process(AudioBlock block) noexcept {
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const float gain = nextGain();
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            block.channel(channel)[sample] *= gain;
        }
    }
    conductance = withoutDenormals(conductance);
}

float OpticalTremoloUnit::nextGain() noexcept {
    // Starts at the lowest point of the wave, so that a scene begins with full volume.
    constexpr double lowestPoint = 0.75;
    const double wave = roundedTriangle(triangleWave(oscillator.next() + lowestPoint), 1.0);
    const double brightness = lampBrightness(wave);
    conductance +=
        (brightness > conductance ? brighteningShare : darkeningShare) * (brightness - conductance);

    // The resistor and the parts before it divide the voltage.
    const float lowest = lowestGain.next();
    const float load = (1.0F / lowest - 1.0F) * static_cast<float>(conductance);
    const float quietShare = smallestQuietShare + quietShareGrowth * (1.0F - lowest);
    const float averagePower = (1.0F - quietShare) + quietShare * lowest * lowest;
    return 1.0F / ((1.0F + load) * std::sqrt(averagePower));
}

} // namespace valtor::engine
