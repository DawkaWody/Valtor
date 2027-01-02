#include "engine/amp/AmpCircuit.h"

#include <cmath>
#include <utility>

namespace valtor::engine {

namespace {

/// Volts at the input jack for a full-scale signal. Guitars peaking at -12 dBFS
/// then deliver 0.25 V, typical of single-coil pickups.
constexpr double inputVoltsAtFullScale = 1.0;

/// Depth lets the power amp amplify bass more, by taking it out of the feedback. Like
/// presence, it comes before the power tubes here. Both values are estimates.
constexpr double depthFrequency = 120.0;
constexpr double depthMaximumDb = 9.0;

/// Replaces the gain that weaker tubes lack, so that swapping them changes the distortion
/// more than the level. Measured at the default knobs. Part of the gain stays missing in
/// front of the power tubes, so that they break up later, as in a real amp.
struct TubeMakeUp {
    /// At the gain knob. Only for many stages in a row, which lose far too much otherwise.
    double gain = 1.0;
    /// Between preamp and power tubes.
    double drive = 1.0;
    /// At the output.
    double level = 1.0;
};

/// What a preamp needs around it.
struct PreampSurroundings {
    /// Compared with other distorting units. Four stages in a row, or power tubes that are
    /// driven hard, fold far more harmonics back as aliasing. They run at twice the usual
    /// rate.
    int extraOversampling;
    /// The tone stack that the drive is meant for.
    ToneStackKind usualToneStack;
    /// Combined loss and gain between preamp and power tubes, where a real amp has its
    /// effects loop or reverb mixer and its phase inverter. Estimates.
    double powerAmpDrive;
    /// Makes all preamps about equally loud at the default knobs.
    double outputGain;
    /// In the order of PreampTube.
    std::array<TubeMakeUp, numPreampTubes> tubeMakeUp;
};

/// In the order of PreampKind.
constexpr std::array<PreampSurroundings, numPreampKinds> surroundings{{
    {.extraOversampling = 1,
     .usualToneStack = ToneStackKind::american,
     .powerAmpDrive = 5.2, // Breakup begins near volume 7.
     .outputGain = 1.0,
     .tubeMakeUp = {{{}, {.drive = 1.5, .level = 1.25}, {.drive = 7.0, .level = 1.6}}}},
    {.extraOversampling = 2,
     .usualToneStack = ToneStackKind::british,
     .powerAmpDrive = 40.0, // Most of the crunch comes from the power tubes.
     .outputGain = 0.17,
     .tubeMakeUp = {{{}, {.drive = 1.5, .level = 1.25}, {.drive = 7.0, .level = 1.6}}}},
    {.extraOversampling = 2,
     .usualToneStack = ToneStackKind::british,
     .powerAmpDrive = 0.38,
     .outputGain = 1.0,
     .tubeMakeUp = {{{}, {.gain = 1.8, .drive = 1.1}, {.gain = 8.0, .drive = 4.0}}}},
}};

const PreampSurroundings& surroundingsOf(PreampKind kind) noexcept {
    return surroundings[static_cast<std::size_t>(kind)];
}

const TubeMakeUp& tubeMakeUpOf(const AmpParts& parts) noexcept {
    return surroundingsOf(parts.preamp).tubeMakeUp[static_cast<std::size_t>(parts.preampTube)];
}

double driveFor(const AmpParts& parts) noexcept {
    const auto& around = surroundingsOf(parts.preamp);
    return around.powerAmpDrive * tubeMakeUpOf(parts).drive *
           (makeUpGain(parts.toneStack) / makeUpGain(around.usualToneStack));
}

/// One set of tubes of each type, made when first asked for.
template <typename Tubes, typename Type, std::size_t Count>
const std::array<const Tubes*, Count>& sharedTubes() {
    static const auto all = []<std::size_t... Index>(std::index_sequence<Index...>) {
        return std::array<Tubes, Count>{Tubes{static_cast<Type>(Index)}...};
    }(std::make_index_sequence<Count>{});
    static const auto pointers = [] {
        std::array<const Tubes*, Count> result{};
        for (std::size_t i = 0; i < Count; ++i) {
            result[i] = &all[i];
        }
        return result;
    }();
    return pointers;
}

} // namespace

AmpTubes AmpTubes::forPreamps(std::span<const PreampKind> preamps) {
    AmpTubes tubes;
    for (const auto preamp : preamps) {
        switch (preamp) {
        case PreampKind::clean:
            tubes.clean = sharedTubes<CleanTubes, PreampTube, numPreampTubes>();
            break;
        case PreampKind::crunch:
            tubes.crunch = sharedTubes<CrunchTubes, PreampTube, numPreampTubes>();
            break;
        case PreampKind::highGain:
            tubes.highGain = sharedTubes<HighGainTubes, PreampTube, numPreampTubes>();
            break;
        }
    }
    tubes.power = sharedTubes<PushPullCurve, PowerTube, numPowerTubes>();
    return tubes;
}

AmpCircuit::Preamp AmpCircuit::makePreamp(const AmpTubes& tubes, const AmpParts& parts) noexcept {
    const auto tube = static_cast<std::size_t>(parts.preampTube);
    switch (parts.preamp) {
    case PreampKind::crunch:
        return CrunchPreamp{*tubes.crunch[tube], parts.toneStack};
    case PreampKind::highGain:
        return HighGainPreamp{*tubes.highGain[tube], parts.toneStack};
    case PreampKind::clean:
        break;
    }
    return CleanPreamp{*tubes.clean[tube], parts.toneStack};
}

/// Like std::visit, but without an exception for a state that can't occur here.
template <typename Callback>
void AmpCircuit::withPreamp(Callback callback) noexcept {
    if (auto* clean = std::get_if<CleanPreamp>(&preamp)) {
        callback(*clean);
    } else if (auto* crunch = std::get_if<CrunchPreamp>(&preamp)) {
        callback(*crunch);
    } else if (auto* highGain = std::get_if<HighGainPreamp>(&preamp)) {
        callback(*highGain);
    }
}

AmpCircuit::AmpCircuit(const AmpTubes& tubes, const AmpParts& parts, double sampleRate) noexcept
    : factor(surroundingsOf(parts.preamp).extraOversampling * oversamplingFactor(parts.quality))
    , oversampler(factor)
    , preamp(makePreamp(tubes, parts))
    , preampGain(tubeMakeUpOf(parts).gain)
    , powerAmpDrive(driveFor(parts))
    , outputGain(surroundingsOf(parts.preamp).outputGain * tubeMakeUpOf(parts).level)
    , powerAmp(*tubes.power[static_cast<std::size_t>(parts.powerTube)], parts.transformer) {
    const double oversampledRate = sampleRate * factor;
    withPreamp([oversampledRate](auto& chosen) { chosen.prepare(oversampledRate); });
    lows.prepare(oversampledRate, depthFrequency);
    powerAmp.prepare(oversampledRate);
}

void AmpCircuit::setKnobs(const AmpKnobs& knobs) noexcept {
    withPreamp([&knobs](auto& chosen) {
        chosen.setToneKnobs(knobs.treble, knobs.mid, knobs.bass);
    });
    depthGain = std::pow(10.0, depthMaximumDb * knobs.depth / 20.0) - 1.0;
    powerAmp.setPresence(knobs.presence);
    powerAmp.setSag(knobs.sag);
}

double AmpCircuit::process(double input, const DirectKnobs& knobs) noexcept {
    powerAmp.setBias(knobs.bias);
    const double gain = preampGain * knobs.gain;
    const double toPowerAmp = powerAmpDrive * knobs.master;
    const double volts = inputVoltsAtFullScale * input;
    // One section after the other. This is faster, because the compiler can build in the
    // power amp once instead of calling it for every sample of each preamp.
    return outputGain * oversampler.processTogether(volts, [&](std::span<double> samples) {
        withPreamp([&](auto& chosen) {
            for (double& sample : samples) {
                sample = toPowerAmp * chosen.process(sample, gain);
            }
        });
        // Only modern amps have a depth knob, and it costs a little time.
        if (std::holds_alternative<HighGainPreamp>(preamp)) {
            for (double& sample : samples) {
                sample += depthGain * lows.process(sample);
            }
        }
        for (double& sample : samples) {
            sample = powerAmp.process(sample);
        }
    });
}

} // namespace valtor::engine
