#include "engine/units/drive/RoundFuzzUnit.h"

#include "engine/dsp/Taper.h"

#include <algorithm>
#include <array>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 5> tags{
    "fuzz", "warm", "vintage", "germanium", "psychedelic"
};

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
    knob("fuzz", "Fuzz", 7.0F),
    knob("tone", "Tone", 6.0F),
    knob("level", "Level", 5.0F),
};

constexpr UnitDescription unitDescription{
    .id = "drive.roundFuzz",
    .name = "Round Fuzz",
    .category = UnitCategory::drive,
    .soundHint = "Thick, warm and woolly. Cleans up when the guitar's volume is turned down.",
    .circuitHint = "Based on 1960s fuzzes with two germanium transistors.",
    .tags = tags,
    .parameters = parameters,
};

/// The 10 nF output capacitor of the original into its 500 kOhm volume pot.
constexpr double outputCapacitorFrequency = 32.0;

// Our addition. The original has no tone knob.
constexpr double toneSeriesOhms = 1e3;
constexpr double tonePotOhms = 50e3;
constexpr double toneFarads = 4.7e-9;

/// Volts at the pedal input for a full-scale signal, the same as in the amps.
constexpr double inputVoltsAtFullScale = 1.0;
/// Makes level 5 about as loud as the bypassed signal.
constexpr double outputLevel = 0.075;

constexpr float knobRange = 10.0F;
/// The last part of the fuzz pot changes the gain a lot, so it moves more slowly.
constexpr double fuzzRampSeconds = 0.05;
constexpr double toneTaper = 0.2;
constexpr double levelTaper = 0.25;

float toneKnobToOhms(float knobValue) noexcept {
    const double share = audioTaper(1.0 - knobValue / knobRange, toneTaper);
    return static_cast<float>(toneSeriesOhms + tonePotOhms * share);
}

float levelKnobToGain(float knobValue) noexcept {
    return static_cast<float>(outputLevel * audioTaper(knobValue / knobRange, levelTaper));
}

} // namespace

RoundFuzzUnit::Circuit::Circuit(Quality quality) noexcept
    : factor(oversamplingFactor(quality))
    , oversampler(factor) {}

void RoundFuzzUnit::Circuit::prepare(double sampleRate) noexcept {
    const double oversampledRate = sampleRate * factor;
    toneFilter.prepare(oversampledRate);
    transistors.prepare(oversampledRate);
    outputCapacitor.prepare(oversampledRate, outputCapacitorFrequency);
}

void RoundFuzzUnit::Circuit::reset() noexcept {
    oversampler.reset();
    transistors.reset();
    outputCapacitor.reset();
    toneFilter.reset();
}

void RoundFuzzUnit::Circuit::setKnobs(double newFuzzPosition, double newToneOhms) noexcept {
    transistors.setFuzz(newFuzzPosition);
    toneFilter.setTimeConstant(newToneOhms * toneFarads);
}

double RoundFuzzUnit::Circuit::process(double input) noexcept {
    return oversampler.process(inputVoltsAtFullScale * input, [this](double value) {
        return toneFilter.process(outputCapacitor.process(transistors.process(value)));
    });
}

RoundFuzzUnit::RoundFuzzUnit() noexcept
    : fuzzPosition(parameters[fuzz].defaultValue / knobRange, fuzzRampSeconds)
    , toneOhms(toneKnobToOhms(parameters[tone].defaultValue))
    , levelGain(levelKnobToGain(parameters[level].defaultValue)) {}

const UnitDescription& RoundFuzzUnit::staticDescription() noexcept {
    return unitDescription;
}

const UnitDescription& RoundFuzzUnit::description() const noexcept {
    return unitDescription;
}

void RoundFuzzUnit::prepare(const ProcessSpec& spec) {
    circuits.prepare(spec);
    fuzzPosition.prepare(spec.sampleRate);
    toneOhms.prepare(spec.sampleRate);
    levelGain.prepare(spec.sampleRate);
    reset();
}

void RoundFuzzUnit::reset() noexcept {
    fuzzPosition.reset();
    toneOhms.reset();
    levelGain.reset();
    circuits.forAll([this](Circuit& circuit) { applyKnobs(circuit); });
    circuits.reset();
}

void RoundFuzzUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float knobValue = std::clamp(value, range.minimum, range.maximum);
    if (index == Parameter::fuzz) {
        fuzzPosition.setTarget(knobValue / knobRange);
    } else if (index == Parameter::tone) {
        toneOhms.setTarget(toneKnobToOhms(knobValue));
    } else {
        levelGain.setTarget(levelKnobToGain(knobValue));
    }
}

void RoundFuzzUnit::setQuality(Quality quality) noexcept {
    circuits.setQuality(quality, [this](Circuit& circuit) { applyKnobs(circuit); });
}

void RoundFuzzUnit::process(AudioBlock block) noexcept {
    circuits.process(block, [this] {
        if (fuzzPosition.isRamping() || toneOhms.isRamping()) {
            static_cast<void>(fuzzPosition.next());
            static_cast<void>(toneOhms.next());
            circuits.forRunning([this](Circuit& circuit) { applyKnobs(circuit); });
        }
        return static_cast<double>(levelGain.next());
    });
}

void RoundFuzzUnit::applyKnobs(Circuit& circuit) const noexcept {
    circuit.setKnobs(fuzzPosition.value(), toneOhms.value());
}

} // namespace valtor::engine
