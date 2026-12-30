#include "engine/units/amp/ModernHighGainAmpUnit.h"

#include "engine/dsp/Taper.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 5> tags{"high-gain", "metal", "lead", "tube", "modern"};

constexpr ParameterDescription
knob(std::string_view id, std::string_view name, float defaultValue) noexcept {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "",
        .minimum = 0.0F,
        .maximum = 10.0F,
        .defaultValue = defaultValue,
    };
}

constexpr std::array parameters{
    knob("gain", "Gain", 6.0F),
    knob("bass", "Bass", 5.0F),
    knob("mid", "Mid", 6.0F),
    knob("treble", "Treble", 4.0F),
    knob("presence", "Presence", 3.0F),
    knob("depth", "Depth", 5.0F),
    knob("master", "Master", 5.0F),
};

constexpr UnitDescription modernHighGainDescription{
    .id = "amp.modernHighGain",
    .name = "Modern High-gain Amp",
    .category = UnitCategory::amp,
    .soundHint = "Tight and saturated, for heavy rhythm and singing leads. Cleans up little.",
    .circuitHint = "Based on four-stage tube heads from the late 1980s and after.",
    .tags = tags,
    .parameters = parameters,
};

/// Volts at the input jack for a full-scale signal. Guitars peaking at -12 dBFS
/// then deliver 0.25 V, typical of single-coil pickups.
constexpr double inputVoltsAtFullScale = 1.0;
/// Combined loss and gain between tone stack and power tubes, where a real amp has
/// its effects loop and phase inverter. An estimate.
constexpr double powerAmpDrive = 0.38;
constexpr double outputLevel = 0.8;

constexpr float knobRange = 10.0F;
constexpr double gainTaper = 0.1;
constexpr double masterTaper = 0.15;
constexpr double trebleTaper = 0.3;
constexpr double bassTaper = 0.1;

/// Depth lets the power amp amplify bass more, by taking it out of the feedback. Like
/// presence, it comes before the power tubes here. Both values are estimates.
constexpr double depthFrequency = 120.0;
constexpr double depthMaximumDb = 9.0;

/// Compared with other distorting units. Four stages in a row fold far more harmonics back
/// as aliasing than one or two, so every quality runs at twice the usual rate.
constexpr int extraOversampling = 2;

/// Samples between two updates of the tone filters.
constexpr int controlInterval = 16;

// The tables take tens of milliseconds to calculate and never change, so all amps share
// them. Only prepare() asks for them, never the audio thread.

const HighGainTubes& sharedTubes() {
    static const HighGainTubes tubes;
    return tubes;
}

const PushPullCurve& sharedPushPullCurve() {
    static const PushPullCurve curve;
    return curve;
}

float gainKnobToShare(float knobValue) noexcept {
    return static_cast<float>(audioTaper(knobValue / knobRange, gainTaper));
}

float masterKnobToShare(float knobValue) noexcept {
    return static_cast<float>(audioTaper(knobValue / knobRange, masterTaper));
}

} // namespace

ModernHighGainAmpUnit::Circuit::Circuit(
    Quality quality, const HighGainTubes& tubes, const PushPullCurve& pushPullCurve
) noexcept
    : factor(extraOversampling * oversamplingFactor(quality))
    , oversampler(factor)
    , preamp(tubes)
    , powerAmp(pushPullCurve) {}

void ModernHighGainAmpUnit::Circuit::prepare(double sampleRate) noexcept {
    const double oversampledRate = sampleRate * factor;
    preamp.prepare(oversampledRate);
    lows.prepare(oversampledRate, depthFrequency);
    powerAmp.prepare(oversampledRate);
}

void ModernHighGainAmpUnit::Circuit::reset() noexcept {
    oversampler.reset();
    preamp.reset();
    lows.reset();
    powerAmp.reset();
}

double ModernHighGainAmpUnit::Circuit::process(double input, const Gains& gains) noexcept {
    return oversampler.process(inputVoltsAtFullScale * input, [&](double value) {
        value = preamp.process(value, gains.gain) * gains.toPowerAmp;
        return powerAmp.process(value + depthGain * lows.process(value));
    });
}

ModernHighGainAmpUnit::Channel::Channel(
    const HighGainTubes& tubes, const PushPullCurve& pushPullCurve
) noexcept
    : circuits{
          Circuit{Quality::eco, tubes, pushPullCurve},
          Circuit{Quality::normal, tubes, pushPullCurve},
          Circuit{Quality::high, tubes, pushPullCurve},
      } {}

ModernHighGainAmpUnit::ModernHighGainAmpUnit()
    : preampGain(gainKnobToShare(parameters[gain].defaultValue))
    , masterGain(masterKnobToShare(parameters[master].defaultValue))
    , bassPosition(parameters[bass].defaultValue / knobRange)
    , midPosition(parameters[mid].defaultValue / knobRange)
    , treblePosition(parameters[treble].defaultValue / knobRange)
    , presencePosition(parameters[presence].defaultValue / knobRange)
    , depthPosition(parameters[depth].defaultValue / knobRange) {}

const UnitDescription& ModernHighGainAmpUnit::staticDescription() noexcept {
    return modernHighGainDescription;
}

const UnitDescription& ModernHighGainAmpUnit::description() const noexcept {
    return modernHighGainDescription;
}

void ModernHighGainAmpUnit::prepare(const ProcessSpec& spec) {
    channels.assign(
        static_cast<std::size_t>(spec.numChannels), {sharedTubes(), sharedPushPullCurve()}
    );
    for (auto& channel : channels) {
        for (auto& circuit : channel.circuits) {
            circuit.prepare(spec.sampleRate);
        }
    }
    qualityFade.prepare(spec.sampleRate);

    preampGain.prepare(spec.sampleRate);
    masterGain.prepare(spec.sampleRate);
    const double controlRate = spec.sampleRate / controlInterval;
    for (auto* position :
         {&bassPosition, &midPosition, &treblePosition, &presencePosition, &depthPosition}) {
        position->prepare(controlRate);
    }
    reset();
}

void ModernHighGainAmpUnit::reset() noexcept {
    for (auto* value :
         {&preampGain,
          &masterGain,
          &bassPosition,
          &midPosition,
          &treblePosition,
          &presencePosition,
          &depthPosition}) {
        value->reset();
    }
    for (auto& channel : channels) {
        for (auto& circuit : channel.circuits) {
            circuit.reset();
        }
    }
    qualityFade.reset();
    for (const auto quality : allQualities) {
        applyToneKnobs(quality);
    }
    samplesUntilControl = 0;
}

void ModernHighGainAmpUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float knobValue = std::clamp(value, range.minimum, range.maximum);
    switch (index) {
    case gain:
        preampGain.setTarget(gainKnobToShare(knobValue));
        break;
    case bass:
        bassPosition.setTarget(knobValue / knobRange);
        break;
    case mid:
        midPosition.setTarget(knobValue / knobRange);
        break;
    case treble:
        treblePosition.setTarget(knobValue / knobRange);
        break;
    case presence:
        presencePosition.setTarget(knobValue / knobRange);
        break;
    case depth:
        depthPosition.setTarget(knobValue / knobRange);
        break;
    default:
        masterGain.setTarget(masterKnobToShare(knobValue));
        break;
    }
}

void ModernHighGainAmpUnit::setQuality(Quality quality) noexcept {
    if (qualityFade.start(quality)) {
        for (auto& channel : channels) {
            channel.circuit(quality).reset();
        }
        applyToneKnobs(quality);
    }
}

void ModernHighGainAmpUnit::process(AudioBlock block) noexcept {
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const auto playing = qualityFade.playing();
        const auto coming = qualityFade.coming();
        const double comingShare = qualityFade.advance();
        if (samplesUntilControl == 0) {
            samplesUntilControl = controlInterval;
            if (areToneKnobsMoving()) {
                advanceToneKnobs();
                applyToneKnobs(playing);
                if (coming != playing) {
                    applyToneKnobs(coming);
                }
            }
        }
        --samplesUntilControl;

        const Gains gains{
            .gain = preampGain.next(), .toPowerAmp = powerAmpDrive * masterGain.next()
        };
        for (int index = 0; index < block.numChannels(); ++index) {
            auto& channel = channels[static_cast<std::size_t>(index)];
            float& audio = block.channel(index)[sample];
            const double input = audio;
            double output = channel.circuit(playing).process(input, gains);
            if (coming != playing) {
                output += comingShare * (channel.circuit(coming).process(input, gains) - output);
            }
            audio = static_cast<float>(outputLevel * output);
        }
    }
}

bool ModernHighGainAmpUnit::areToneKnobsMoving() const noexcept {
    return bassPosition.isRamping() || midPosition.isRamping() || treblePosition.isRamping() ||
           presencePosition.isRamping() || depthPosition.isRamping();
}

void ModernHighGainAmpUnit::advanceToneKnobs() noexcept {
    for (auto* position :
         {&bassPosition, &midPosition, &treblePosition, &presencePosition, &depthPosition}) {
        static_cast<void>(position->next());
    }
}

void ModernHighGainAmpUnit::applyToneKnobs(Quality quality) noexcept {
    const double trebleShare = audioTaper(treblePosition.value(), trebleTaper);
    const double bassShare = audioTaper(bassPosition.value(), bassTaper);
    const double depthGain = std::pow(10.0, depthMaximumDb * depthPosition.value() / 20.0) - 1.0;
    for (auto& channel : channels) {
        auto& circuit = channel.circuit(quality);
        circuit.preamp.setToneControls(trebleShare, midPosition.value(), bassShare);
        circuit.powerAmp.setPresence(presencePosition.value());
        circuit.depthGain = depthGain;
    }
}

} // namespace valtor::engine
