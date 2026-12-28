// A simplified model of phaser pedals with four transistor-controlled stages.
//
// F. Eichas et al. (DAFx-14, 2014) describe the circuit: four equal first-order
// all-pass stages, moved together by one oscillator and added to the clean sound,
// with resonant feedback in later versions. R. Kiiski, F. Esqueda and V. Valimaki,
// "Time-Variant Gray-Box Modeling of a Phaser Pedal" (DAFx-16, 2016) measured a
// relative with more stages: equal parts of both sounds, a speed knob from about
// 0.1 to 3.7 Hz with an exponential course, and a slightly curved triangle wave.
// No code was adapted.
//
// The range of the sweep, its exponential course and the amount and low cut of the
// feedback are our own estimates.

#include "engine/units/modulation/FourStagePhaserUnit.h"

#include "engine/dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 4> tags{"vintage", "swirl", "funk", "lead"};

constexpr std::array parameters{
    ParameterDescription{
        .id = "rate",
        .name = "Rate",
        .unitOfMeasure = "Hz",
        .minimum = 0.1F,
        .maximum = 5.0F,
        .defaultValue = 0.5F,
        .scale = ParameterScale::logarithmic,
    },
    ParameterDescription{
        .id = "depth",
        .name = "Depth",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 75.0F,
    },
    ParameterDescription{
        .id = "resonance",
        .name = "Resonance",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 30.0F,
    },
};

constexpr UnitDescription phaserDescription{
    .id = "modulation.fourStagePhaser",
    .name = "4-stage Phaser",
    .category = UnitCategory::modulation,
    .soundHint = "A slow, chewy swirl that moves through the sound. More resonance makes it "
                 "sharper and more vocal.",
    .circuitHint = "Based on 1970s phaser pedals with four transistor-controlled stages.",
    .tags = tags,
    .parameters = parameters,
};

/// Each stage turns the phase by a quarter cycle here, in the middle of the sweep.
/// The notches are at 0.41 and 2.41 times this frequency.
constexpr double centreFrequency = 750.0;
/// How far the sweep goes to each side at full depth.
constexpr float maximumSwingOctaves = 1.7F;
constexpr double sweepRampSeconds = 0.1;
constexpr double roundness = 0.3;

/// Far enough below 1 to never whistle.
constexpr float maximumFeedback = 0.55F;
/// Makes up for the notches, which take away about half of the power.
constexpr double plainGain = 0.72;
/// Feedback without low notes, which would otherwise boom.
constexpr double feedbackLowCutFrequency = 200.0;

/// The share that a one-pole low-pass filter takes from each new sample
/// (bilinear transform, exact at the given frequency).
double lowPassShareFor(double frequency, double sampleRate) noexcept {
    const double warped = std::tan(std::numbers::pi * frequency / sampleRate);
    return warped / (1.0 + warped);
}

} // namespace

FourStagePhaserUnit::FourStagePhaserUnit()
    : swingOctaves(0.0F, sweepRampSeconds) {
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        setParameter(static_cast<int>(i), parameters[i].defaultValue);
    }
}

const UnitDescription& FourStagePhaserUnit::staticDescription() noexcept {
    return phaserDescription;
}

const UnitDescription& FourStagePhaserUnit::description() const noexcept {
    return phaserDescription;
}

void FourStagePhaserUnit::prepare(const ProcessSpec& spec) {
    sampleRate = spec.sampleRate;
    feedbackLowCut = lowPassShareFor(feedbackLowCutFrequency, sampleRate);
    channels.resize(static_cast<std::size_t>(spec.numChannels));
    oscillator.prepare(sampleRate);
    swingOctaves.prepare(sampleRate);
    feedbackGain.prepare(sampleRate);
    reset();
}

void FourStagePhaserUnit::reset() noexcept {
    std::ranges::fill(channels, Channel{});
    oscillator.reset();
    swingOctaves.reset();
    feedbackGain.reset();
}

void FourStagePhaserUnit::setParameter(int index, float value) noexcept {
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
        swingOctaves.setTarget(maximumSwingOctaves * clamped / 100.0F);
        break;
    default:
        feedbackGain.setTarget(maximumFeedback * clamped / 100.0F);
        break;
    }
}

void FourStagePhaserUnit::process(AudioBlock block) noexcept {
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const auto settings = nextSettings();
        for (int index = 0; index < block.numChannels(); ++index) {
            float& audio = block.channel(index)[sample];
            auto& channel = channels[static_cast<std::size_t>(index)];
            audio = static_cast<float>(channel.process(audio, settings));
        }
    }

    // Channels that are missing now start like the first one if they appear later.
    for (std::size_t index = 0; index < channels.size(); ++index) {
        if (index >= static_cast<std::size_t>(block.numChannels())) {
            channels[index] = channels.front();
        }
        channels[index].removeDenormals();
    }
}

FourStagePhaserUnit::Settings FourStagePhaserUnit::nextSettings() noexcept {
    const double movement = roundedTriangle(triangleWave(oscillator.next()), roundness);
    const double frequency = centreFrequency * std::exp2(swingOctaves.next() * movement);
    const double feedback = feedbackGain.next();
    return {
        .lowPassShare = lowPassShareFor(frequency, sampleRate),
        .feedback = feedback,
        .feedbackLowCut = feedbackLowCut,
        // A compromise between low notes, which the feedback doesn't lift, and the
        // peak and treble, which it does. Keeps a guitar about equally loud.
        .outputGain = plainGain * std::sqrt(std::sqrt(1.0 - feedback)),
    };
}

double FourStagePhaserUnit::Channel::process(double input, const Settings& settings) noexcept {
    // The feedback needs the output of the stages before it is known. Every part is
    // linear, so output = through * stage input + remembered can be solved directly.
    // This keeps the tuning right, unlike feedback that is one sample late.
    const double direct = 2.0 * settings.lowPassShare - 1.0;
    double through = 1.0;
    double remembered = 0.0;
    for (const double state : stages) {
        through *= direct;
        remembered = direct * remembered + 2.0 * (1.0 - settings.lowPassShare) * state;
    }
    const double loop = settings.feedback * (1.0 - settings.feedbackLowCut);
    const double stageInput = (input + loop * (remembered - feedbackLows)) / (1.0 - loop * through);

    double shifted = stageInput;
    for (double& state : stages) {
        // An all-pass stage: twice the low-pass filter minus the input.
        const double change = settings.lowPassShare * (shifted - state);
        const double low = state + change;
        state = low + change;
        shifted = 2.0 * low - shifted;
    }
    const double lowsChange = settings.feedbackLowCut * (shifted - feedbackLows);
    feedbackLows += 2.0 * lowsChange;

    // Both have the same feedback, so the notches stay fully deep.
    return settings.outputGain * (stageInput + shifted);
}

void FourStagePhaserUnit::Channel::removeDenormals() noexcept {
    for (double& state : stages) {
        state = withoutDenormals(state);
    }
    feedbackLows = withoutDenormals(feedbackLows);
}

} // namespace valtor::engine
