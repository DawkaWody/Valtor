#include "engine/units/drive/MidPushOverdriveUnit.h"

#include "engine/dsp/Taper.h"

#include <algorithm>
#include <array>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 5> tags{"overdrive", "mids", "soft clip", "boost", "blues"};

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
    knob("drive", "Drive", 5.0F),
    knob("tone", "Tone", 5.0F),
    // Pushes the amp. At 5, a clean amp with scooped mids would get quieter.
    knob("level", "Level", 7.0F),
    diodeParameter,
};

constexpr UnitDescription midPushDescription{
    .id = "drive.midPushOverdrive",
    .name = "Mid-push Overdrive",
    .category = UnitCategory::drive,
    .soundHint = "Smooth, singing overdrive with tight bass. Helps solos cut through.",
    .circuitHint = "Based on late 1970s op-amp overdrives with diodes in the feedback loop.",
    .tags = tags,
    .parameters = parameters,
};

/// Bass below 720 Hz gets less and less gain, so it stays out of the clipping.
constexpr FeedbackClipperParts clipperParts{
    .groundOhms = 4.7e3,
    .groundFarads = 47e-9,
    .feedbackFarads = 51e-12,
};
constexpr double minimumDriveOhms = 51e3;
constexpr double drivePotOhms = 500e3;

/// Volts at the pedal input for a full-scale signal, the same as in the amps.
constexpr double inputVoltsAtFullScale = 1.0;
/// Makes level 5 about as loud as the bypassed signal.
constexpr double outputLevel = 0.9;
/// In the order of DiodeKind, measured with a guitar at the default knobs.
constexpr DiodeSwitch::MakeUpGains diodeMakeUpGains{1.0, 0.3, 3.85};

constexpr float knobRange = 10.0F;
constexpr double driveTaper = 0.3;
constexpr double levelTaper = 0.25;
constexpr double outputCapacitorFrequency = 10.0;

/// Samples between two updates of the tone filter.
constexpr int controlInterval = 16;

float driveKnobToOhms(float knobValue) noexcept {
    const double share = audioTaper(knobValue / knobRange, driveTaper);
    return static_cast<float>(minimumDriveOhms + drivePotOhms * share);
}

float levelKnobToGain(float knobValue) noexcept {
    return static_cast<float>(outputLevel * audioTaper(knobValue / knobRange, levelTaper));
}

/// The tone stage: a low-pass filter, then an op-amp whose tone pot sends treble
/// either to ground (position 0) or into the feedback loop, which boosts it
/// (position 1). Worked out from the circuit and turned into a digital filter
/// with the bilinear transform.
BiquadCoefficients toneCoefficients(double sampleRate, double position) noexcept {
    constexpr double seriesOhms = 1e3;
    constexpr double biasOhms = 10e3;
    constexpr double feedbackOhms = 1e3;
    constexpr double potOhms = 20e3;
    constexpr double wiperOhms = 220.0;
    constexpr double farads = 220e-9; // Both capacitors.

    // Analogue filter: (1 + n1 s) / (d0 + d1 s + d2 s^2)
    const double wiperSeconds = farads * (wiperOhms + position * (1.0 - position) * potOhms);
    const double seriesSeconds = farads * seriesOhms;
    constexpr double d0 = 1.0 + seriesOhms / biasOhms;
    const double n1 = wiperSeconds + position * farads * feedbackOhms;
    const double d1 = d0 * wiperSeconds + seriesSeconds + (1.0 - position) * seriesSeconds;
    const double d2 = seriesSeconds * wiperSeconds;

    const double k = 2.0 * sampleRate;
    const double a0 = d0 + d1 * k + d2 * k * k;
    return {
        .b0 = (1.0 + n1 * k) / a0,
        .b1 = 2.0 / a0,
        .b2 = (1.0 - n1 * k) / a0,
        .a1 = 2.0 * (d0 - d2 * k * k) / a0,
        .a2 = (d0 - d1 * k + d2 * k * k) / a0,
    };
}

} // namespace

MidPushOverdriveUnit::Circuit::Circuit(Quality quality) noexcept
    : factor(oversamplingFactor(quality))
    , oversampler(factor)
    , clipper(clipperParts) {}

void MidPushOverdriveUnit::Circuit::prepare(double sampleRate) noexcept {
    oversampledRate = sampleRate * factor;
    clipper.prepare(oversampledRate);
    outputCapacitor.prepare(oversampledRate, outputCapacitorFrequency);
}

void MidPushOverdriveUnit::Circuit::reset() noexcept {
    oversampler.reset();
    clipper.reset();
    toneFilter.reset();
    outputCapacitor.reset();
}

double MidPushOverdriveUnit::Circuit::process(double input) noexcept {
    return oversampler.process(inputVoltsAtFullScale * input, [this](double value) {
        return outputCapacitor.process(toneFilter.process(clipper.process(value)));
    });
}

MidPushOverdriveUnit::MidPushOverdriveUnit() noexcept
    : driveOhms(driveKnobToOhms(parameters[drive].defaultValue))
    , levelGain(levelKnobToGain(parameters[level].defaultValue))
    , tonePosition(parameters[tone].defaultValue / knobRange)
    , diodeSwitch(diodeMakeUpGains) {}

const UnitDescription& MidPushOverdriveUnit::staticDescription() noexcept {
    return midPushDescription;
}

const UnitDescription& MidPushOverdriveUnit::description() const noexcept {
    return midPushDescription;
}

void MidPushOverdriveUnit::prepare(const ProcessSpec& spec) {
    channels.assign(static_cast<std::size_t>(spec.numChannels), {});
    for (auto& channel : channels) {
        for (auto& circuit : channel.circuits) {
            circuit.prepare(spec.sampleRate);
        }
    }
    qualityFade.prepare(spec.sampleRate);
    driveOhms.prepare(spec.sampleRate);
    levelGain.prepare(spec.sampleRate);
    tonePosition.prepare(spec.sampleRate / controlInterval);
    diodeSwitch.prepare(spec.sampleRate);
    reset();
}

void MidPushOverdriveUnit::reset() noexcept {
    driveOhms.reset();
    levelGain.reset();
    tonePosition.reset();
    diodeSwitch.reset();
    for (auto& channel : channels) {
        for (auto& circuit : channel.circuits) {
            circuit.reset();
        }
    }
    qualityFade.reset();
    for (const auto quality : allQualities) {
        applyTone(quality);
        applyDiodes(quality);
    }
    samplesUntilControl = 0;
}

void MidPushOverdriveUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float knobValue = std::clamp(value, range.minimum, range.maximum);
    if (index == Parameter::drive) {
        driveOhms.setTarget(driveKnobToOhms(knobValue));
    } else if (index == Parameter::tone) {
        tonePosition.setTarget(knobValue / knobRange);
    } else if (index == Parameter::diodes) {
        diodeSwitch.choose(knobValue);
    } else {
        levelGain.setTarget(levelKnobToGain(knobValue));
    }
}

void MidPushOverdriveUnit::setQuality(Quality quality) noexcept {
    if (qualityFade.start(quality)) {
        for (auto& channel : channels) {
            channel.circuit(quality).reset();
        }
        applyTone(quality);
        applyDiodes(quality);
    }
}

void MidPushOverdriveUnit::process(AudioBlock block) noexcept {
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const auto playing = qualityFade.playing();
        const auto coming = qualityFade.coming();
        const double comingShare = qualityFade.advance();
        if (samplesUntilControl == 0) {
            samplesUntilControl = controlInterval;
            if (tonePosition.isRamping()) {
                static_cast<void>(tonePosition.next());
                applyTone(playing);
                if (coming != playing) {
                    applyTone(coming);
                }
            }
        }
        --samplesUntilControl;

        if (diodeSwitch.isMoving()) {
            diodeSwitch.advance();
            applyDiodes(playing);
            if (coming != playing) {
                applyDiodes(coming);
            }
        }

        const double feedbackOhms = driveOhms.next();
        const double gain = levelGain.next() * diodeSwitch.makeUpGain();
        for (int index = 0; index < block.numChannels(); ++index) {
            auto& channel = channels[static_cast<std::size_t>(index)];
            float& audio = block.channel(index)[sample];
            auto& circuit = channel.circuit(playing);
            const double input = audio;
            circuit.clipper.setFeedbackOhms(feedbackOhms);
            double output = circuit.process(input);
            if (coming != playing) {
                auto& comingCircuit = channel.circuit(coming);
                comingCircuit.clipper.setFeedbackOhms(feedbackOhms);
                output += comingShare * (comingCircuit.process(input) - output);
            }
            audio = static_cast<float>(gain * output);
        }
    }
}

void MidPushOverdriveUnit::applyTone(Quality quality) noexcept {
    for (auto& channel : channels) {
        auto& circuit = channel.circuit(quality);
        circuit.toneFilter.setCoefficients(
            toneCoefficients(circuit.oversampledRate, tonePosition.value())
        );
    }
}

void MidPushOverdriveUnit::applyDiodes(Quality quality) noexcept {
    for (auto& channel : channels) {
        channel.circuit(quality).clipper.setDiodes(diodeSwitch.pair());
    }
}

} // namespace valtor::engine
