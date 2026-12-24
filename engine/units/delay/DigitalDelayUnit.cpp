#include "engine/units/delay/DigitalDelayUnit.h"

#include "engine/dsp/Denormals.h"
#include "engine/dsp/DryWetMix.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 3> tags{"clean", "echo", "ambient"};

// The feedback limit keeps the loop below 1, so it always fades out.
constexpr std::array parameters{
    ParameterDescription{
        .id = "time",
        .name = "Time",
        .unitOfMeasure = "ms",
        .minimum = 20.0F,
        .maximum = 1500.0F,
        .defaultValue = 380.0F,
        .scale = ParameterScale::logarithmic,
    },
    ParameterDescription{
        .id = "feedback",
        .name = "Feedback",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 90.0F,
        .defaultValue = 35.0F,
    },
    ParameterDescription{
        .id = "tone",
        .name = "Tone",
        .unitOfMeasure = "Hz",
        .minimum = 800.0F,
        .maximum = 16000.0F,
        .defaultValue = 5000.0F,
        .scale = ParameterScale::logarithmic,
    },
    ParameterDescription{
        .id = "mix",
        .name = "Mix",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 25.0F,
    },
};

constexpr UnitDescription delayDescription{
    .id = "delay.digital",
    .name = "Digital Delay",
    .category = UnitCategory::delay,
    .soundHint = "Clear, exact echoes. Lower the tone to let them sink behind the guitar.",
    .circuitHint = "A studio-style digital echo with a treble filter in the repeats.",
    .tags = tags,
    .parameters = parameters,
    .longestEchoGapSeconds = 1.6F, // A little more than the longest time.
};

} // namespace

DigitalDelayUnit::DigitalDelayUnit()
    : timeMs(parameters[Parameter::time].defaultValue)
    , toneFrequency(parameters[Parameter::tone].defaultValue)
    , feedbackGain(parameters[Parameter::feedback].defaultValue / 100.0F)
    , mixAmount(parameters[Parameter::mix].defaultValue / 100.0F) {}

const UnitDescription& DigitalDelayUnit::staticDescription() noexcept {
    return delayDescription;
}

const UnitDescription& DigitalDelayUnit::description() const noexcept {
    return delayDescription;
}

void DigitalDelayUnit::prepare(const ProcessSpec& spec) {
    sampleRate = spec.sampleRate;
    const double maximumSeconds = parameters[Parameter::time].maximum * 0.001;
    channels.resize(static_cast<std::size_t>(spec.numChannels));
    for (auto& channel : channels) {
        channel.line.prepare(static_cast<int>(std::ceil(maximumSeconds * sampleRate)));
    }
    updateTime();
    updateTone();
    delaySamples.prepare(sampleRate);
    feedbackGain.prepare(sampleRate);
    toneAmount.prepare(sampleRate);
    mixAmount.prepare(sampleRate);
    reset();
}

void DigitalDelayUnit::reset() noexcept {
    for (auto& channel : channels) {
        channel.line.reset();
        channel.toneState = 0.0F;
    }
    delaySamples.reset();
    feedbackGain.reset();
    toneAmount.reset();
    mixAmount.reset();
}

void DigitalDelayUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float clamped = std::clamp(value, range.minimum, range.maximum);
    switch (index) {
    case Parameter::time:
        timeMs = clamped;
        updateTime();
        break;
    case Parameter::feedback:
        feedbackGain.setTarget(clamped / 100.0F);
        break;
    case Parameter::tone:
        toneFrequency = clamped;
        updateTone();
        break;
    default:
        mixAmount.setTarget(clamped / 100.0F);
        break;
    }
}

void DigitalDelayUnit::process(AudioBlock block) noexcept {
    const auto numPlaying = static_cast<std::size_t>(block.numChannels());
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        static_cast<void>(delaySamples.advance());
        const float currentFeedback = feedbackGain.next();
        const float currentTone = toneAmount.next();
        const auto gains = dryWetGains(mixAmount.next());

        float toRemember = 0.0F;
        for (std::size_t channel = 0; channel < channels.size(); ++channel) {
            if (channel < numPlaying) {
                float& audio = block.channel(static_cast<int>(channel))[sample];
                const float echo = channels[channel].nextEcho(delaySamples, currentTone);
                toRemember = withoutDenormals(audio + currentFeedback * echo);
                audio = gains.dry * audio + gains.wet * echo;
            }
            // Missing channels record the last one that plays, so that echoes
            // stay whole when the signal becomes stereo.
            channels[channel].line.push(toRemember);
        }
    }

    for (std::size_t channel = numPlaying; channel < channels.size(); ++channel) {
        channels[channel].toneState = channels.front().toneState;
    }
}

float DigitalDelayUnit::Channel::nextEcho(const DelayTimeFade& times, float toneShare) noexcept {
    float echo = line.read(static_cast<int>(times.next()));
    if (times.isFading()) {
        const float previousEcho = line.read(static_cast<int>(times.previous()));
        echo = previousEcho + times.amount() * (echo - previousEcho);
    }
    toneState = withoutDenormals(toneState + toneShare * (echo - toneState));
    return toneState;
}

void DigitalDelayUnit::updateTime() noexcept {
    delaySamples.setTarget(static_cast<float>(std::round(timeMs * 0.001 * sampleRate)));
}

void DigitalDelayUnit::updateTone() noexcept {
    // A one-pole low-pass filter. It never amplifies, so the loop stays stable.
    const double angle = 2.0 * std::numbers::pi * toneFrequency / sampleRate;
    toneAmount.setTarget(static_cast<float>(1.0 - std::exp(-angle)));
}

} // namespace valtor::engine
