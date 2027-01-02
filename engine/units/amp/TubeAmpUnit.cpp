#include "engine/units/amp/TubeAmpUnit.h"

#include "engine/dsp/Taper.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace valtor::engine {

namespace {

constexpr float knobRange = 10.0F;
constexpr double outputLevel = 0.8;
/// At 5, a level knob changes nothing.
constexpr double levelTaper = 0.25;

/// Samples between two updates of the filters.
constexpr int controlInterval = 16;

float taperedShare(float position, double taper) noexcept {
    return static_cast<float>(audioTaper(position, taper));
}

} // namespace

TubeAmpUnit::TubeAmpUnit(const TubeAmpDesign& ampDesign)
    : design(ampDesign)
    , wantedParts(ampDesign.parts)
    , builtParts(ampDesign.parts)
    , partsFade(ampDesign.parts) {
    const auto parameters = design.description.parameters;
    assert(parameters.size() == design.controls.size());
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        set(design.controls[i], parameters[i].defaultValue);
    }
}

const UnitDescription& TubeAmpUnit::description() const noexcept {
    return design.description;
}

void TubeAmpUnit::prepare(const ProcessSpec& spec) {
    currentSampleRate = spec.sampleRate;
    tubes = AmpTubes::forPreamps(design.preamps);
    const AmpCircuit circuit{tubes, wantedParts, spec.sampleRate};
    channels.assign(static_cast<std::size_t>(spec.numChannels), {circuit, circuit});
    partsFade.prepare(spec.sampleRate);

    for (auto* value : {&gain, &master, &bias, &level}) {
        value->prepare(spec.sampleRate);
    }
    for (auto* position : positions.all()) {
        position->prepare(spec.sampleRate / controlInterval);
    }
    reset();
}

void TubeAmpUnit::reset() noexcept {
    for (auto* value : {&gain, &master, &bias, &level}) {
        value->reset();
    }
    for (auto* position : positions.all()) {
        position->reset();
    }
    partsFade.reset();
    static_cast<void>(partsFade.start(wantedParts)); // Nothing has played yet, so at once.
    playing = 0;
    build(playing, partsFade.playing());
    samplesUntilControl = 0;
}

void TubeAmpUnit::setParameter(int index, float value) noexcept {
    const auto parameters = design.description.parameters;
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto position = static_cast<std::size_t>(index);
    const auto& range = parameters[position];
    set(design.controls[position], std::clamp(value, range.minimum, range.maximum));
}

void TubeAmpUnit::set(AmpControl control, float value) noexcept {
    const float position = value / knobRange;
    switch (control) {
    case AmpControl::gain:
        gain.setTarget(taperedShare(position, design.gainTaper));
        break;
    case AmpControl::master:
        master.setTarget(taperedShare(position, design.masterTaper));
        break;
    case AmpControl::level:
        level.setTarget(static_cast<float>(audioTaper(position, levelTaper) / levelTaper));
        break;
    case AmpControl::bass:
        positions.bass.setTarget(position);
        break;
    case AmpControl::mid:
        positions.mid.setTarget(position);
        break;
    case AmpControl::treble:
        positions.treble.setTarget(position);
        break;
    case AmpControl::presence:
        positions.presence.setTarget(position);
        break;
    case AmpControl::depth:
        positions.depth.setTarget(position);
        break;
    case AmpControl::bias:
        bias.setTarget(position);
        break;
    case AmpControl::sag:
        positions.sag.setTarget(position);
        break;
    default:
        choosePart(control, static_cast<int>(std::lround(value)));
        break;
    }
}

void TubeAmpUnit::choosePart(AmpControl control, int choice) noexcept {
    switch (control) {
    case AmpControl::preamp:
        wantedParts.preamp = static_cast<PreampKind>(choice);
        break;
    case AmpControl::preampTube:
        wantedParts.preampTube = static_cast<PreampTube>(choice);
        break;
    case AmpControl::toneStack:
        wantedParts.toneStack = static_cast<ToneStackKind>(choice);
        break;
    case AmpControl::powerTube:
        wantedParts.powerTube = static_cast<PowerTube>(choice);
        break;
    case AmpControl::transformer:
        wantedParts.transformer = static_cast<TransformerKind>(choice);
        break;
    default:
        break; // The others are knobs.
    }
}

void TubeAmpUnit::setQuality(Quality quality) noexcept {
    wantedParts.quality = quality;
}

/// Begins to change to the wanted parts, unless another change is still running.
void TubeAmpUnit::changeParts() noexcept {
    if (partsFade.start(wantedParts)) {
        build(1 - playing, wantedParts);
    } else if (!partsFade.isChanging() && builtParts != partsFade.playing()) {
        build(playing, partsFade.playing());
    }
}

void TubeAmpUnit::build(std::size_t circuit, const AmpParts& parts) noexcept {
    for (auto& channel : channels) {
        channel[circuit] = AmpCircuit{tubes, parts, currentSampleRate};
    }
    builtParts = parts;
    applyKnobs(circuit);
}

void TubeAmpUnit::process(AudioBlock block) noexcept {
    changeParts();
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const bool isChanging = partsFade.isChanging();
        const double comingShare = partsFade.advance();
        if (samplesUntilControl == 0) {
            samplesUntilControl = controlInterval;
            advanceKnobs();
        }
        --samplesUntilControl;

        const AmpCircuit::DirectKnobs knobs{
            .gain = gain.next(), .master = master.next(), .bias = bias.next()
        };
        const double outputGain = outputLevel * level.next();
        for (int index = 0; index < block.numChannels(); ++index) {
            auto& channel = channels[static_cast<std::size_t>(index)];
            float& audio = block.channel(index)[sample];
            const double input = audio;
            double output = channel[playing].process(input, knobs);
            if (isChanging) {
                output += comingShare * (channel[1 - playing].process(input, knobs) - output);
            }
            audio = static_cast<float>(outputGain * output);
        }
        if (isChanging && !partsFade.isChanging()) {
            playing = 1 - playing;
        }
    }
}

void TubeAmpUnit::advanceKnobs() noexcept {
    const auto moving = positions.all();
    if (std::ranges::none_of(moving, &SmoothedValue::isRamping)) {
        return;
    }
    for (auto* position : moving) {
        static_cast<void>(position->next());
    }
    applyKnobs(playing);
    if (partsFade.isChanging()) {
        applyKnobs(1 - playing);
    }
}

void TubeAmpUnit::applyKnobs(std::size_t circuit) noexcept {
    const AmpKnobs knobs{
        .bass = positions.bass.value(),
        .mid = positions.mid.value(),
        .treble = positions.treble.value(),
        .presence = positions.presence.value(),
        .depth = positions.depth.value(),
        .sag = positions.sag.value(),
    };
    for (auto& channel : channels) {
        channel[circuit].setKnobs(knobs);
    }
}

} // namespace valtor::engine
