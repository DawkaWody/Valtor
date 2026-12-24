#include "engine/units/reverb/RoomReverbUnit.h"

#include "engine/dsp/DryWetMix.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 3> tags{"ambient", "natural", "stereo"};

constexpr std::array parameters{
    ParameterDescription{
        .id = "size",
        .name = "Size",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 40.0F,
    },
    ParameterDescription{
        .id = "decay",
        .name = "Decay",
        .unitOfMeasure = "s",
        .minimum = 0.2F,
        .maximum = 5.0F,
        .defaultValue = 0.9F,
        .scale = ParameterScale::logarithmic,
    },
    ParameterDescription{
        .id = "damping",
        .name = "Damping",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 50.0F,
    },
    ParameterDescription{
        .id = "mix",
        .name = "Mix",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 20.0F,
    },
};

constexpr UnitDescription roomDescription{
    .id = "reverb.room",
    .name = "Room Reverb",
    .category = UnitCategory::reverb,
    .soundHint = "Puts the guitar in a real-sounding room and spreads it in stereo.",
    .circuitHint = "A studio-style digital reverb, not based on a classic circuit.",
    .tags = tags,
    .parameters = parameters,
    .makesStereo = true,
    .longestEchoGapSeconds = 0.5F,
};

/// Keeps the reverb of low notes from turning muddy.
constexpr double lowCutFrequency = 90.0;

/// Short echoes, different on each side for a wide sound.
constexpr std::array<AllpassDiffuser::StageTimes, 2> diffuserMs{{
    {1.31, 2.17, 3.53, 5.09},
    {1.49, 1.97, 3.89, 4.73},
}};

/// Full damping makes treble fade ten times faster than low notes.
float trebleDecayRatio(float dampingPercent) noexcept {
    return std::pow(0.1F, dampingPercent / 100.0F);
}

float roomScale(float sizePercent) noexcept {
    using Tail = FeedbackDelayNetwork;
    return std::lerp(Tail::minimumSize, Tail::maximumSize, sizePercent / 100.0F);
}

} // namespace

RoomReverbUnit::RoomReverbUnit() {
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        setParameter(static_cast<int>(i), parameters[i].defaultValue);
    }
}

const UnitDescription& RoomReverbUnit::staticDescription() noexcept {
    return roomDescription;
}

const UnitDescription& RoomReverbUnit::description() const noexcept {
    return roomDescription;
}

void RoomReverbUnit::prepare(const ProcessSpec& spec) {
    constexpr double butterworth = std::numbers::sqrt2 / 2.0;
    for (std::size_t side = 0; side < inputs.size(); ++side) {
        inputs[side].lowCut.setCoefficients(
            BiquadCoefficients::highPass(spec.sampleRate, lowCutFrequency, butterworth)
        );
        inputs[side].diffuser.prepare(spec.sampleRate, diffuserMs[side]);
    }
    tail.prepare(spec.sampleRate);
    mixAmount.prepare(spec.sampleRate);
    reset();
}

void RoomReverbUnit::reset() noexcept {
    for (auto& input : inputs) {
        input.lowCut.reset();
        input.diffuser.reset();
    }
    tail.reset();
    mixAmount.reset();
}

void RoomReverbUnit::setParameter(int index, float value) noexcept {
    if (index < 0 || index >= static_cast<int>(parameters.size())) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float clamped = std::clamp(value, range.minimum, range.maximum);
    switch (index) {
    case Parameter::size:
        tail.setSize(roomScale(clamped));
        break;
    case Parameter::decay:
        tail.setDecaySeconds(clamped);
        break;
    case Parameter::damping:
        tail.setTrebleDecayRatio(trebleDecayRatio(clamped));
        break;
    default:
        mixAmount.setTarget(clamped / 100.0F);
        break;
    }
}

void RoomReverbUnit::process(AudioBlock block) noexcept {
    if (block.numChannels() == 0) {
        return;
    }
    // Mono sound feeds both sides. Only the left side is then heard.
    const auto left = block.channel(0);
    const auto right = block.channel(std::min(1, block.numChannels() - 1));
    const bool isStereo = block.numChannels() > 1;

    for (std::size_t sample = 0; sample < left.size(); ++sample) {
        const StereoSample dry{.left = left[sample], .right = right[sample]};
        const auto wet = tail.process({
            .left = inputs[0].process(dry.left),
            .right = inputs[1].process(dry.right),
        });
        const auto gains = dryWetGains(mixAmount.next());
        left[sample] = gains.dry * dry.left + gains.wet * wet.left;
        if (isStereo) {
            right[sample] = gains.dry * dry.right + gains.wet * wet.right;
        }
    }

    for (auto& input : inputs) {
        input.lowCut.removeDenormals();
    }
}

float RoomReverbUnit::InputSide::process(float input) noexcept {
    return diffuser.process(static_cast<float>(lowCut.process(input)));
}

} // namespace valtor::engine
