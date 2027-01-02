#include "engine/units/drive/HardClipDistortionUnit.h"

#include "engine/dsp/FeedbackDiodeClipper.h"
#include "engine/dsp/Taper.h"

#include <algorithm>
#include <array>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 5> tags{"distortion", "hard clip", "rock", "punk", "gritty"};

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
    knob("distortion", "Distortion", 5.0F),
    knob("tone", "Tone", 5.0F),
    knob("level", "Level", 5.0F),
    diodeParameter,
};

constexpr UnitDescription unitDescription{
    .id = "drive.hardClipDistortion",
    .name = "Hard-clip Distortion",
    .category = UnitCategory::drive,
    .soundHint = "Rough and aggressive with a hard edge. Fills out chords and riffs.",
    .circuitHint = "Based on late 1970s distortions with a slow op-amp and diodes to ground.",
    .tags = tags,
    .parameters = parameters,
};

// The classic circuit is analysed in https://cushychicken.github.io/ltspice-proco-rat:
// its two resistors to ground, the largest gain of 2300, the slow op-amp, the diodes
// and the range of the filter from 475 Hz to 32 kHz. The capacitors are the values
// commonly given for it, not measured by us.
constexpr OpAmpGainParts gainParts{
    .groundPaths = {{
        {.ohms = 47.0, .farads = 2.2e-6},
        {.ohms = 560.0, .farads = 4.7e-6},
    }},
    // Nominal values of the LM308 with its usual 30 pF capacitor.
    .gainBandwidthHertz = 1e6,
    .voltsPerSecond = 0.3e6,
    // Our estimate for a 9 V battery.
    .maximumVolts = 4.0,
};
constexpr double minimumFeedbackOhms = 400.0;
/// A quarter of the original, whose last part mostly adds hum and hiss.
constexpr double distortionPotOhms = 25e3;
constexpr double diodeSeriesOhms = 1e3;
constexpr double couplingFrequency = 30.0;
constexpr double toneSeriesOhms = 1.5e3;
constexpr double tonePotOhms = 100e3;
constexpr double toneFarads = 3.3e-9;

/// Volts at the pedal input for a full-scale signal, the same as in the amps.
constexpr double inputVoltsAtFullScale = 1.0;
/// Makes level 5 about as loud as the bypassed signal.
constexpr double outputLevel = 0.38;
/// In the order of DiodeKind, measured with a guitar at the default knobs.
constexpr DiodeSwitch::MakeUpGains diodeMakeUpGains{1.0, 0.38, 2.26};

constexpr float knobRange = 10.0F;
constexpr double distortionTaper = 0.15;
constexpr double toneTaper = 0.12;
constexpr double levelTaper = 0.25;

float distortionKnobToOhms(float knobValue) noexcept {
    const double share = audioTaper(knobValue / knobRange, distortionTaper);
    return static_cast<float>(minimumFeedbackOhms + distortionPotOhms * share);
}

/// The original knob gets darker when turned up. This one gets brighter.
float toneKnobToOhms(float knobValue) noexcept {
    const double share = audioTaper(1.0 - knobValue / knobRange, toneTaper);
    return static_cast<float>(toneSeriesOhms + tonePotOhms * share);
}

float levelKnobToGain(float knobValue) noexcept {
    return static_cast<float>(outputLevel * audioTaper(knobValue / knobRange, levelTaper));
}

/// Clipping to ground bends the wave so sharply that its harmonics fade slowly. At
/// 8 times the rate too many of them would still fold back for the high quality.
constexpr int clippingOversampling(Quality quality) noexcept {
    return quality == Quality::high ? 16 : oversamplingFactor(quality);
}

} // namespace

HardClipDistortionUnit::Circuit::Circuit(Quality quality) noexcept
    : factor(clippingOversampling(quality))
    , oversampler(factor)
    , gainStage(gainParts) {}

void HardClipDistortionUnit::Circuit::prepare(double sampleRate) noexcept {
    const double oversampledRate = sampleRate * factor;
    toneFilter.prepare(oversampledRate);
    gainStage.prepare(oversampledRate);
    couplingCapacitor.prepare(oversampledRate, couplingFrequency);
}

void HardClipDistortionUnit::Circuit::reset() noexcept {
    oversampler.reset();
    gainStage.reset();
    couplingCapacitor.reset();
    diodeVolts = 0.0;
    toneFilter.reset();
}

void HardClipDistortionUnit::Circuit::setKnobs(
    double newFeedbackOhms, double newToneOhms, const DiodePair& newDiodes
) noexcept {
    gainStage.setFeedbackOhms(newFeedbackOhms);
    toneFilter.setTimeConstant(newToneOhms * toneFarads);
    diodes = newDiodes;
}

double HardClipDistortionUnit::Circuit::process(double input) noexcept {
    return oversampler.process(inputVoltsAtFullScale * input, [this](double value) {
        constexpr double conductance = 1.0 / diodeSeriesOhms;
        const double volts = couplingCapacitor.process(gainStage.process(value));
        diodeVolts = diodePairVolts(volts * conductance, conductance, diodeVolts, diodes);
        return toneFilter.process(diodeVolts);
    });
}

HardClipDistortionUnit::HardClipDistortionUnit() noexcept
    : feedbackOhms(distortionKnobToOhms(parameters[distortion].defaultValue))
    , toneOhms(toneKnobToOhms(parameters[tone].defaultValue))
    , levelGain(levelKnobToGain(parameters[level].defaultValue))
    , diodeSwitch(diodeMakeUpGains) {}

const UnitDescription& HardClipDistortionUnit::staticDescription() noexcept {
    return unitDescription;
}

const UnitDescription& HardClipDistortionUnit::description() const noexcept {
    return unitDescription;
}

void HardClipDistortionUnit::prepare(const ProcessSpec& spec) {
    circuits.prepare(spec);
    feedbackOhms.prepare(spec.sampleRate);
    toneOhms.prepare(spec.sampleRate);
    levelGain.prepare(spec.sampleRate);
    diodeSwitch.prepare(spec.sampleRate);
    reset();
}

void HardClipDistortionUnit::reset() noexcept {
    feedbackOhms.reset();
    toneOhms.reset();
    levelGain.reset();
    diodeSwitch.reset();
    circuits.forAll([this](Circuit& circuit) { applyKnobs(circuit); });
    circuits.reset();
}

void HardClipDistortionUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float knobValue = std::clamp(value, range.minimum, range.maximum);
    if (index == Parameter::distortion) {
        feedbackOhms.setTarget(distortionKnobToOhms(knobValue));
    } else if (index == Parameter::tone) {
        toneOhms.setTarget(toneKnobToOhms(knobValue));
    } else if (index == Parameter::diodes) {
        diodeSwitch.choose(knobValue);
    } else {
        levelGain.setTarget(levelKnobToGain(knobValue));
    }
}

void HardClipDistortionUnit::setQuality(Quality quality) noexcept {
    circuits.setQuality(quality, [this](Circuit& circuit) { applyKnobs(circuit); });
}

void HardClipDistortionUnit::process(AudioBlock block) noexcept {
    circuits.process(block, [this] {
        if (feedbackOhms.isRamping() || toneOhms.isRamping() || diodeSwitch.isMoving()) {
            static_cast<void>(feedbackOhms.next());
            static_cast<void>(toneOhms.next());
            if (diodeSwitch.isMoving()) {
                diodeSwitch.advance();
            }
            circuits.forRunning([this](Circuit& circuit) { applyKnobs(circuit); });
        }
        return levelGain.next() * diodeSwitch.makeUpGain();
    });
}

void HardClipDistortionUnit::applyKnobs(Circuit& circuit) const noexcept {
    circuit.setKnobs(feedbackOhms.value(), toneOhms.value(), diodeSwitch.pair());
}

} // namespace valtor::engine
