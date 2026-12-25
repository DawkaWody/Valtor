#include "engine/units/drive/CleanBoostUnit.h"

#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 4> tags{"boost", "clean", "transparent", "loud"};

constexpr ParameterDescription decibelKnob(
    std::string_view id, std::string_view name, float minimum, float maximum, float defaultValue
) noexcept {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "dB",
        .minimum = minimum,
        .maximum = maximum,
        .defaultValue = defaultValue,
    };
}

constexpr std::array parameters{
    decibelKnob("boost", "Boost", 0.0F, 20.0F, 8.0F),
    decibelKnob("bass", "Bass", -10.0F, 10.0F, 0.0F),
    decibelKnob("treble", "Treble", -10.0F, 10.0F, 0.0F),
};

constexpr UnitDescription unitDescription{
    .id = "drive.cleanBoost",
    .name = "Clean Boost",
    .category = UnitCategory::drive,
    .soundHint = "The same sound, only louder. Pushes an amp into its own breakup.",
    .circuitHint = "Based on 1970s single op-amp boosters, with bass and treble knobs added.",
    .tags = tags,
    .parameters = parameters,
};

// The classic circuit is a non-inverting op-amp with up to 26 dB of gain and a flat
// response, as analysed in https://electrosmash.com/mxr-microamp. Here the gain ends at 20 dB,
// because more only squashes the sound against the supply. Both tone knobs, their
// frequencies and the limits below are our own choices.
constexpr double bassFrequency = 200.0;
constexpr double trebleFrequency = 2000.0;
constexpr double shelfQ = 0.5;
constexpr double inputCapacitorFrequency = 10.0;

/// Volts at the pedal input for a full-scale signal, the same as in the amps.
constexpr double inputVoltsAtFullScale = 1.0;
/// Common op-amps stop about a volt before each end of a 9 V battery.
constexpr double maximumVolts = 3.5;
constexpr double cleanVolts = 3.0;

/// Exact up to cleanVolts, then bends quickly towards maximumVolts.
double limitToSupply(double volts) noexcept {
    const double size = std::abs(volts);
    if (size <= cleanVolts) {
        return volts;
    }
    constexpr double room = maximumVolts - cleanVolts;
    return std::copysign(cleanVolts + room * std::tanh((size - cleanVolts) / room), volts);
}

} // namespace

CleanBoostUnit::Circuit::Circuit(Quality quality) noexcept
    : oversampler(oversamplingFactor(quality)) {}

void CleanBoostUnit::Circuit::prepare(double sampleRate) noexcept {
    inputCapacitor.prepare(sampleRate, inputCapacitorFrequency);
}

void CleanBoostUnit::Circuit::reset() noexcept {
    oversampler.reset();
    inputCapacitor.reset();
    bassFilter.reset();
    trebleFilter.reset();
}

void CleanBoostUnit::Circuit::setTone(
    const BiquadCoefficients& bass, const BiquadCoefficients& treble
) noexcept {
    bassFilter.setCoefficients(bass);
    trebleFilter.setCoefficients(treble);
}

double CleanBoostUnit::Circuit::process(double input) noexcept {
    // The tone knobs come before the limit, so that no setting gets past it.
    const double volts = inputCapacitor.process(inputVoltsAtFullScale * input);
    const double boosted = gain * trebleFilter.process(bassFilter.process(volts));
    return oversampler.process(boosted, limitToSupply);
}

CleanBoostUnit::CleanBoostUnit() noexcept
    : boostGain(decibelsToGain(parameters[boost].defaultValue))
    , bassDb(parameters[bass].defaultValue)
    , trebleDb(parameters[treble].defaultValue) {}

const UnitDescription& CleanBoostUnit::staticDescription() noexcept {
    return unitDescription;
}

const UnitDescription& CleanBoostUnit::description() const noexcept {
    return unitDescription;
}

void CleanBoostUnit::prepare(const ProcessSpec& spec) {
    circuits.prepare(spec);
    toneSampleRate = spec.sampleRate;
    boostGain.prepare(spec.sampleRate);
    bassDb.prepare(spec.sampleRate);
    trebleDb.prepare(spec.sampleRate);
    reset();
}

void CleanBoostUnit::reset() noexcept {
    boostGain.reset();
    bassDb.reset();
    trebleDb.reset();
    updateTone();
    circuits.forAll([this](Circuit& circuit) { applyKnobs(circuit); });
    circuits.reset();
}

void CleanBoostUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float knobValue = std::clamp(value, range.minimum, range.maximum);
    if (index == Parameter::boost) {
        boostGain.setTarget(decibelsToGain(knobValue));
    } else if (index == Parameter::bass) {
        bassDb.setTarget(knobValue);
    } else {
        trebleDb.setTarget(knobValue);
    }
}

void CleanBoostUnit::setQuality(Quality quality) noexcept {
    circuits.setQuality(quality, [this](Circuit& circuit) { applyKnobs(circuit); });
}

void CleanBoostUnit::process(AudioBlock block) noexcept {
    circuits.process(block, [this] {
        const bool isToneMoving = bassDb.isRamping() || trebleDb.isRamping();
        if (isToneMoving) {
            static_cast<void>(bassDb.next());
            static_cast<void>(trebleDb.next());
            updateTone();
        }
        if (isToneMoving || boostGain.isRamping()) {
            static_cast<void>(boostGain.next());
            circuits.forRunning([this](Circuit& circuit) { applyKnobs(circuit); });
        }
        return 1.0;
    });
}

void CleanBoostUnit::applyKnobs(Circuit& circuit) const noexcept {
    circuit.gain = boostGain.value();
    circuit.setTone(bassCoefficients, trebleCoefficients);
}

void CleanBoostUnit::updateTone() noexcept {
    bassCoefficients =
        BiquadCoefficients::lowShelf(toneSampleRate, bassFrequency, shelfQ, bassDb.value());
    trebleCoefficients =
        BiquadCoefficients::highShelf(toneSampleRate, trebleFrequency, shelfQ, trebleDb.value());
}

} // namespace valtor::engine
