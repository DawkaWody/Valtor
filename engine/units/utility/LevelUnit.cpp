#include "engine/units/utility/LevelUnit.h"

#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <array>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 1> tags{"clean"};

constexpr std::array parameters{
    ParameterDescription{
        .id = "level",
        .name = "Level",
        .unitOfMeasure = "dB",
        .minimum = -60.0F,
        .maximum = 12.0F,
        .defaultValue = 0.0F,
    },
};

constexpr UnitDescription levelDescription{
    .id = "utility.level",
    .name = "Level",
    .category = UnitCategory::utility,
    .soundHint = "Louder or quieter, with no change in tone.",
    .circuitHint = "An ideal volume control, not based on a classic circuit.",
    .tags = tags,
    .parameters = parameters,
};

} // namespace

const UnitDescription& LevelUnit::staticDescription() noexcept {
    return levelDescription;
}

const UnitDescription& LevelUnit::description() const noexcept {
    return levelDescription;
}

void LevelUnit::prepare(const ProcessSpec& spec) {
    gain.prepare(spec.sampleRate);
}

void LevelUnit::reset() noexcept {
    gain.reset();
}

void LevelUnit::setParameter(int index, float value) noexcept {
    if (index == Parameter::level) {
        const auto& range = parameters[Parameter::level];
        gain.setTarget(decibelsToGain(std::clamp(value, range.minimum, range.maximum)));
    }
}

void LevelUnit::process(AudioBlock block) noexcept {
    for (int sample = 0; sample < block.numSamples(); ++sample) {
        const float currentGain = gain.next();
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            block.channel(channel)[static_cast<std::size_t>(sample)] *= currentGain;
        }
    }
}

} // namespace valtor::engine
