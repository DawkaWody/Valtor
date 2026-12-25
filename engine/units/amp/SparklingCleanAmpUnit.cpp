#include "engine/units/amp/SparklingCleanAmpUnit.h"

#include "engine/dsp/Taper.h"

#include <algorithm>
#include <array>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 5> tags{"clean", "bright", "tube", "american", "vintage"};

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
    knob("volume", "Volume", 3.5F),
    knob("bass", "Bass", 5.0F),
    knob("mid", "Mid", 5.0F),
    knob("treble", "Treble", 5.0F),
    knob("presence", "Presence", 3.0F),
    knob("master", "Master", 5.0F),
};

constexpr UnitDescription sparklingCleanDescription{
    .id = "amp.sparklingClean",
    .name = "Sparkling Clean Amp",
    .category = UnitCategory::amp,
    .soundHint = "Clear and lively with deep bass and glassy highs. Breaks up gently when loud.",
    .circuitHint = "Based on 1960s American combo circuits.",
    .tags = tags,
    .parameters = parameters,
};

// Part values of a 1960s American combo with separate treble, mid and bass knobs.
constexpr TriodeCircuit triodeCircuit{
    .supplyVolts = 270.0,
    .plateOhms = 100e3,
    .cathodeOhms = 1500.0,
};
constexpr TriodeInput inputStageParts{
    .sourceOhms = 34e3, // Two 68 kOhm resistors in parallel at the input jack.
    .couplingFarads = 22e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 25e-6,
};
constexpr TriodeInput secondStageParts{
    .sourceOhms = 100e3,
    .couplingFarads = 22e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 25e-6,
};
constexpr ToneStackParts toneStackParts{
    .trebleOhms = 250e3,
    .bassOhms = 250e3,
    .midOhms = 10e3,
    .slopeOhms = 100e3,
    .trebleFarads = 250e-12,
    .bassFarads = 100e-9,
    .midFarads = 47e-9,
};

/// Volts at the input jack for a full-scale signal. Guitars peaking at -12 dBFS
/// then deliver 0.25 V, typical of single-coil pickups.
constexpr double inputVoltsAtFullScale = 1.0;
/// Combined loss and gain between second tube and power tubes, where a real amp
/// has its reverb mixer and phase inverter. Set so that breakup begins near 7.
constexpr double powerAmpDrive = 5.2;
constexpr double outputLevel = 0.8;

constexpr float knobRange = 10.0F;
constexpr double volumeTaper = 0.15;
constexpr double toneTaper = 0.3;

/// Samples between two updates of the tone filters.
constexpr int controlInterval = 16;

// The tables take tens of milliseconds to calculate and never change, so all amps share
// them. Only prepare() asks for them, never the audio thread.

const TriodeCurve& sharedTriodeCurve() {
    static const TriodeCurve curve{triodeCircuit};
    return curve;
}

const PushPullCurve& sharedPushPullCurve() {
    static const PushPullCurve curve;
    return curve;
}

float volumeKnobToGain(float knobValue) noexcept {
    return static_cast<float>(audioTaper(knobValue / knobRange, volumeTaper));
}

} // namespace

SparklingCleanAmpUnit::Circuit::Circuit(
    Quality quality, const TriodeCurve& triodeCurve, const PushPullCurve& pushPullCurve
) noexcept
    : factor(oversamplingFactor(quality))
    , oversampler(factor)
    , inputStage(triodeCurve, inputStageParts)
    , toneStack(toneStackParts)
    , secondStage(triodeCurve, secondStageParts)
    , powerAmp(pushPullCurve) {}

void SparklingCleanAmpUnit::Circuit::prepare(double sampleRate) noexcept {
    const double oversampledRate = sampleRate * factor;
    inputStage.prepare(oversampledRate);
    toneStack.prepare(oversampledRate);
    secondStage.prepare(oversampledRate);
    powerAmp.prepare(oversampledRate);
}

void SparklingCleanAmpUnit::Circuit::reset() noexcept {
    oversampler.reset();
    inputStage.reset();
    toneStack.reset();
    secondStage.reset();
    powerAmp.reset();
}

double SparklingCleanAmpUnit::Circuit::process(double input, const Gains& gains) noexcept {
    return oversampler.process(inputVoltsAtFullScale * input, [&](double value) {
        value = toneStack.process(inputStage.process(value));
        value = secondStage.process(value * gains.toSecondStage);
        return powerAmp.process(value * gains.toPowerAmp);
    });
}

SparklingCleanAmpUnit::Channel::Channel(
    const TriodeCurve& triodeCurve, const PushPullCurve& pushPullCurve
) noexcept
    : circuits{
          Circuit{Quality::eco, triodeCurve, pushPullCurve},
          Circuit{Quality::normal, triodeCurve, pushPullCurve},
          Circuit{Quality::high, triodeCurve, pushPullCurve},
      } {}

SparklingCleanAmpUnit::SparklingCleanAmpUnit()
    : volumeGain(volumeKnobToGain(parameters[volume].defaultValue))
    , masterGain(volumeKnobToGain(parameters[master].defaultValue))
    , bassPosition(parameters[bass].defaultValue / knobRange)
    , midPosition(parameters[mid].defaultValue / knobRange)
    , treblePosition(parameters[treble].defaultValue / knobRange)
    , presencePosition(parameters[presence].defaultValue / knobRange) {}

const UnitDescription& SparklingCleanAmpUnit::staticDescription() noexcept {
    return sparklingCleanDescription;
}

const UnitDescription& SparklingCleanAmpUnit::description() const noexcept {
    return sparklingCleanDescription;
}

void SparklingCleanAmpUnit::prepare(const ProcessSpec& spec) {
    channels.assign(
        static_cast<std::size_t>(spec.numChannels), {sharedTriodeCurve(), sharedPushPullCurve()}
    );
    for (auto& channel : channels) {
        for (auto& circuit : channel.circuits) {
            circuit.prepare(spec.sampleRate);
        }
    }
    qualityFade.prepare(spec.sampleRate);

    volumeGain.prepare(spec.sampleRate);
    masterGain.prepare(spec.sampleRate);
    const double controlRate = spec.sampleRate / controlInterval;
    for (auto* position : {&bassPosition, &midPosition, &treblePosition, &presencePosition}) {
        position->prepare(controlRate);
    }
    reset();
}

void SparklingCleanAmpUnit::reset() noexcept {
    for (auto* value :
         {&volumeGain,
          &masterGain,
          &bassPosition,
          &midPosition,
          &treblePosition,
          &presencePosition}) {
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

void SparklingCleanAmpUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float knobValue = std::clamp(value, range.minimum, range.maximum);
    switch (index) {
    case volume:
        volumeGain.setTarget(volumeKnobToGain(knobValue));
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
    default:
        masterGain.setTarget(volumeKnobToGain(knobValue));
        break;
    }
}

void SparklingCleanAmpUnit::setQuality(Quality quality) noexcept {
    if (qualityFade.start(quality)) {
        for (auto& channel : channels) {
            channel.circuit(quality).reset();
        }
        applyToneKnobs(quality);
    }
}

void SparklingCleanAmpUnit::process(AudioBlock block) noexcept {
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
            .toSecondStage = volumeGain.next(), .toPowerAmp = powerAmpDrive * masterGain.next()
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

bool SparklingCleanAmpUnit::areToneKnobsMoving() const noexcept {
    return bassPosition.isRamping() || midPosition.isRamping() || treblePosition.isRamping() ||
           presencePosition.isRamping();
}

void SparklingCleanAmpUnit::advanceToneKnobs() noexcept {
    for (auto* position : {&bassPosition, &midPosition, &treblePosition, &presencePosition}) {
        static_cast<void>(position->next());
    }
}

void SparklingCleanAmpUnit::applyToneKnobs(Quality quality) noexcept {
    const double trebleShare = audioTaper(treblePosition.value(), toneTaper);
    const double bassShare = audioTaper(bassPosition.value(), toneTaper);
    for (auto& channel : channels) {
        auto& circuit = channel.circuit(quality);
        circuit.toneStack.setControls(trebleShare, midPosition.value(), bassShare);
        circuit.powerAmp.setPresence(presencePosition.value());
    }
}

} // namespace valtor::engine
