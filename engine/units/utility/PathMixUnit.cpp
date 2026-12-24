#include "engine/units/utility/PathMixUnit.h"

#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 1> tags{"clean"};

constexpr std::array parameters{
    // Two paths at half level are as loud as the sound before the split.
    ParameterDescription{
        .id = "level",
        .name = "Level",
        .unitOfMeasure = "dB",
        .minimum = -60.0F,
        .maximum = 12.0F,
        .defaultValue = -6.0F,
    },
    ParameterDescription{
        .id = "pan",
        .name = "Pan",
        .unitOfMeasure = "%",
        .minimum = -100.0F,
        .maximum = 100.0F,
        .defaultValue = 0.0F,
    },
};

constexpr UnitDescription describePath(std::string_view id, std::string_view name) {
    return {
        .id = id,
        .name = name,
        .category = UnitCategory::utility,
        .soundHint = "Level and left-right position of this path where the two merge.",
        .circuitHint = "New units go onto this path while it is selected.",
        .tags = tags,
        .parameters = parameters,
        .makesStereo = true,
    };
}

constexpr std::array descriptions{
    describePath("split.pathA", "Path A"),
    describePath("split.pathB", "Path B"),
};

} // namespace

PathMixUnit::PathMixUnit(int pathIndex)
    : pathDescription(&descriptions.at(static_cast<std::size_t>(pathIndex)))
    , gain(decibelsToGain(parameters[Parameter::level].defaultValue)) {}

const UnitDescription& PathMixUnit::description() const noexcept {
    return *pathDescription;
}

void PathMixUnit::prepare(const ProcessSpec& spec) {
    gain.prepare(spec.sampleRate);
    left.prepare(spec.sampleRate);
    right.prepare(spec.sampleRate);
}

void PathMixUnit::reset() noexcept {
    gain.reset();
    left.reset();
    right.reset();
}

void PathMixUnit::setParameter(int index, float value) noexcept {
    assert(index == Parameter::level || index == Parameter::pan);
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float safe = std::clamp(value, range.minimum, range.maximum);
    if (index == Parameter::level) {
        gain.setTarget(decibelsToGain(safe));
        return;
    }
    if (safe == 0.0F) {
        left.setTarget(1.0F); // Exact, where the sine would round.
        right.setTarget(1.0F);
        return;
    }
    // The power of both sides together stays the same wherever the path is.
    const float angle = (safe / range.maximum + 1.0F) * std::numbers::pi_v<float> / 4.0F;
    left.setTarget(std::numbers::sqrt2_v<float> * std::max(0.0F, std::cos(angle)));
    right.setTarget(std::numbers::sqrt2_v<float> * std::sin(angle));
}

void PathMixUnit::process(AudioBlock block) noexcept {
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const float currentGain = gain.next();
        const std::array sides{left.next(), right.next()};
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            // A single channel has no sides.
            const float side =
                block.numChannels() == 1 ? 1.0F : sides[static_cast<std::size_t>(channel % 2)];
            block.channel(channel)[sample] *= currentGain * side;
        }
    }
}

} // namespace valtor::engine
