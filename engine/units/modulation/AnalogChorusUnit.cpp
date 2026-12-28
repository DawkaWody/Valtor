// A simplified model of chorus pedals with a bucket-brigade delay chip.
//
// C. Raffel and J. Smith, "Practical Modeling of Bucket-Brigade Device Circuits"
// (DAFx-10, 2010) describe the structure: a clean path plus a delay swept by an
// oscillator, low-pass filters around the delay, and no compander, because such
// short delays distort little. They also show that chips with 1024 stages need
// clocks far above the audio range for delays this short, so the clock leaves no
// audible trace and isn't modelled. No code was adapted.
//
// The delay times, filter frequencies and the shape of the sweep are our own
// estimates.

#include "engine/units/modulation/AnalogChorusUnit.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 4> tags{"clean", "warm", "ambient", "vintage"};

constexpr std::array parameters{
    ParameterDescription{
        .id = "rate",
        .name = "Rate",
        .unitOfMeasure = "Hz",
        .minimum = 0.1F,
        .maximum = 5.0F,
        .defaultValue = 0.9F,
        .scale = ParameterScale::logarithmic,
    },
    ParameterDescription{
        .id = "depth",
        .name = "Depth",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 60.0F,
    },
    ParameterDescription{
        .id = "mix",
        .name = "Mix",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 50.0F,
    },
};

constexpr UnitDescription chorusDescription{
    .id = "modulation.analogChorus",
    .name = "Analog Chorus",
    .category = UnitCategory::modulation,
    .soundHint = "Warm shimmer, like two guitars playing together. Wide after the cabinet. "
                 "Turn the mix up fully for vibrato.",
    .circuitHint = "Based on late 1970s chorus pedals with a bucket-brigade delay chip.",
    .tags = tags,
    .parameters = parameters,
};

constexpr double centreMs = 5.0;
/// How far the delay moves to each side at full depth.
constexpr float maximumSwingMs = 2.5F;
constexpr double longestDelayMs = centreMs + maximumSwingMs;
/// Slow, because a moving delay bends the pitch.
constexpr double depthRampSeconds = 0.25;

/// Real oscillators don't turn round abruptly either.
constexpr double roundness = 0.4;
/// The right side is half a cycle ahead of the left.
constexpr double sideOffset = 0.5;

/// Keeps the lowest notes from being cancelled by their copy.
constexpr double lowCutFrequency = 80.0;
constexpr double trebleCutFrequency = 7000.0;
/// Together these make a fourth-order Butterworth filter.
constexpr std::array<double, 2> trebleCutQ{0.541, 1.307};

} // namespace

AnalogChorusUnit::AnalogChorusUnit()
    : swingMs(0.0F, depthRampSeconds) {
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        setParameter(static_cast<int>(i), parameters[i].defaultValue);
    }
}

const UnitDescription& AnalogChorusUnit::staticDescription() noexcept {
    return chorusDescription;
}

const UnitDescription& AnalogChorusUnit::description() const noexcept {
    return chorusDescription;
}

void AnalogChorusUnit::prepare(const ProcessSpec& spec) {
    constexpr int interpolationSamples = 4;
    samplesPerMs = spec.sampleRate * 0.001;
    channels.resize(static_cast<std::size_t>(spec.numChannels));
    for (auto& channel : channels) {
        channel.filters[0].setCoefficients(
            BiquadCoefficients::highPass(spec.sampleRate, lowCutFrequency, 0.5)
        );
        for (std::size_t i = 0; i < trebleCutQ.size(); ++i) {
            channel.filters[i + 1].setCoefficients(
                BiquadCoefficients::lowPass(spec.sampleRate, trebleCutFrequency, trebleCutQ[i])
            );
        }
        channel.line.prepare(
            static_cast<int>(std::ceil(longestDelayMs * samplesPerMs)) + interpolationSamples
        );
    }
    oscillator.prepare(spec.sampleRate);
    swingMs.prepare(spec.sampleRate);
    dryGain.prepare(spec.sampleRate);
    wetGain.prepare(spec.sampleRate);
    reset();
}

void AnalogChorusUnit::reset() noexcept {
    for (auto& channel : channels) {
        for (auto& filter : channel.filters) {
            filter.reset();
        }
        channel.line.reset();
    }
    oscillator.reset();
    swingMs.reset();
    dryGain.reset();
    wetGain.reset();
}

void AnalogChorusUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float clamped = std::clamp(value, range.minimum, range.maximum);
    switch (index) {
    case Parameter::rate:
        oscillator.setRate(clamped);
        break;
    case Parameter::depth:
        swingMs.setTarget(maximumSwingMs * clamped / 100.0F);
        break;
    default:
        setMix(clamped);
        break;
    }
}

/// The two sounds are mostly out of step, so equal power keeps the loudness.
void AnalogChorusUnit::setMix(float percent) noexcept {
    const float angle = 0.5F * std::numbers::pi_v<float> * percent / 100.0F;
    dryGain.setTarget(std::cos(angle));
    wetGain.setTarget(std::sin(angle));
}

void AnalogChorusUnit::process(AudioBlock block) noexcept {
    const auto numPlaying = static_cast<std::size_t>(block.numChannels());
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const double phase = oscillator.next();
        const double swing = swingMs.next();
        const float dry = dryGain.next();
        const float wet = wetGain.next();

        float filtered = 0.0F;
        for (std::size_t index = 0; index < channels.size(); ++index) {
            auto& channel = channels[index];
            if (index >= numPlaying) {
                // Records the last side that plays, for when the sound becomes stereo.
                channel.line.push(filtered);
                continue;
            }
            float& audio = block.channel(static_cast<int>(index))[sample];
            filtered = channel.filter(audio);
            channel.line.push(filtered);

            const double position = phase + sideOffset * static_cast<double>(index);
            const double movement = roundedTriangle(triangleWave(position), roundness);
            const float copy = channel.read((centreMs + swing * movement) * samplesPerMs);
            audio = dry * audio + wet * copy;
        }
    }

    for (std::size_t index = 0; index < channels.size(); ++index) {
        if (index >= numPlaying) {
            channels[index].filters = channels.front().filters;
        }
        for (auto& filter : channels[index].filters) {
            filter.removeDenormals();
        }
    }
}

float AnalogChorusUnit::Channel::filter(float input) noexcept {
    double value = input;
    for (auto& stage : filters) {
        value = stage.process(value);
    }
    return static_cast<float>(value);
}

float AnalogChorusUnit::Channel::read(double delaySamples) const noexcept {
    return line.readBeforeNewest(static_cast<float>(delaySamples));
}

} // namespace valtor::engine
