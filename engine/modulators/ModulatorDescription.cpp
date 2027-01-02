#include "engine/modulators/ModulatorDescription.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace valtor::engine {

namespace {

struct NoteLength {
    std::string_view name;
    double beats;
};

// Presets store the position in this list, so new lengths go to the end.
constexpr std::array noteLengths{
    NoteLength{.name = "4/1", .beats = 16.0},
    NoteLength{.name = "2/1", .beats = 8.0},
    NoteLength{.name = "1/1", .beats = 4.0},
    NoteLength{.name = "1/2 dotted", .beats = 3.0},
    NoteLength{.name = "1/2", .beats = 2.0},
    NoteLength{.name = "1/4 dotted", .beats = 1.5},
    NoteLength{.name = "1/2 triplet", .beats = 4.0 / 3.0},
    NoteLength{.name = "1/4", .beats = 1.0},
    NoteLength{.name = "1/8 dotted", .beats = 0.75},
    NoteLength{.name = "1/4 triplet", .beats = 2.0 / 3.0},
    NoteLength{.name = "1/8", .beats = 0.5},
    NoteLength{.name = "1/8 triplet", .beats = 1.0 / 3.0},
    NoteLength{.name = "1/16", .beats = 0.25},
};
constexpr float quarterNote = 7.0F;
constexpr float eighthNote = 10.0F;

constexpr auto lengthNames = [] {
    std::array<std::string_view, noteLengths.size()> names;
    for (std::size_t i = 0; i < names.size(); ++i) {
        names[i] = noteLengths[i].name;
    }
    return names;
}();

// In the order of LfoShape.
constexpr std::array<std::string_view, 6> shapeNames{
    "Sine", "Triangle", "Ramp up", "Ramp down", "Square", "Random"
};
constexpr std::array<std::string_view, 2> syncNames{"Free", "Tempo"};
constexpr std::array<std::string_view, maximumSequencerSteps - 1> stepNames{
    "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"
};

constexpr ParameterDescription choice(
    std::string_view id,
    std::string_view name,
    std::span<const std::string_view> choices,
    float normal = 0.0F
) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "",
        .minimum = 0.0F,
        .maximum = static_cast<float>(choices.size() - 1),
        .defaultValue = normal,
        .choices = choices,
    };
}

constexpr ParameterDescription
rateKnob(std::string_view name, std::string_view unit, float low, float high, float normal) {
    return {
        .id = "rate",
        .name = name,
        .unitOfMeasure = unit,
        .minimum = low,
        .maximum = high,
        .defaultValue = normal,
        .scale = ParameterScale::logarithmic,
    };
}

constexpr ParameterDescription
timeKnob(std::string_view id, std::string_view name, float low, float high, float normal) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "ms",
        .minimum = low,
        .maximum = high,
        .defaultValue = normal,
        .scale = ParameterScale::logarithmic,
    };
}

// In the order of LfoSetting.
constexpr std::array lfoParameters{
    choice("shape", "Shape", shapeNames),
    choice("sync", "Timing", syncNames),
    rateKnob("Rate", "Hz", 0.02F, 20.0F, 1.0F),
    choice("length", "Cycle", lengthNames, quarterNote),
    ParameterDescription{
        .id = "phase",
        .name = "Phase",
        .unitOfMeasure = "°",
        .minimum = 0.0F,
        .maximum = 360.0F,
        .defaultValue = 0.0F,
    },
};

// In the order of EnvelopeSetting.
constexpr std::array envelopeParameters{
    ParameterDescription{
        .id = "sensitivity",
        .name = "Sensitivity",
        .unitOfMeasure = "dB",
        .minimum = 0.0F,
        .maximum = 48.0F,
        .defaultValue = 18.0F,
    },
    timeKnob("attack", "Attack", 1.0F, 500.0F, 10.0F),
    timeKnob("release", "Release", 10.0F, 3000.0F, 250.0F),
};

constexpr ParameterDescription levelKnob(std::string_view id, std::string_view name, float normal) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "%",
        .minimum = -100.0F,
        .maximum = 100.0F,
        .defaultValue = normal,
    };
}

// In the order of SequencerSetting. The levels start as a simple pattern, so that a
// new sequencer can be heard at once.
constexpr std::array sequencerParameters{
    choice("steps", "Steps", stepNames, 6.0F),
    choice("sync", "Timing", syncNames),
    rateKnob("Rate", "steps/s", 0.1F, 20.0F, 4.0F),
    choice("length", "Step length", lengthNames, eighthNote),
    ParameterDescription{
        .id = "glide",
        .name = "Glide",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 0.0F,
    },
    levelKnob("level1", "Step 1", 100.0F),
    levelKnob("level2", "Step 2", 0.0F),
    levelKnob("level3", "Step 3", 50.0F),
    levelKnob("level4", "Step 4", 0.0F),
    levelKnob("level5", "Step 5", 100.0F),
    levelKnob("level6", "Step 6", 0.0F),
    levelKnob("level7", "Step 7", 50.0F),
    levelKnob("level8", "Step 8", -50.0F),
    levelKnob("level9", "Step 9", 0.0F),
    levelKnob("level10", "Step 10", 0.0F),
    levelKnob("level11", "Step 11", 0.0F),
    levelKnob("level12", "Step 12", 0.0F),
    levelKnob("level13", "Step 13", 0.0F),
    levelKnob("level14", "Step 14", 0.0F),
    levelKnob("level15", "Step 15", 0.0F),
    levelKnob("level16", "Step 16", 0.0F),
};
static_assert(
    sequencerParameters.size() == SequencerSetting::firstLevel + std::size_t{maximumSequencerSteps}
);

// In the order of ModulatorKind.
constexpr std::array<ModulatorDescription, numModulatorKinds> descriptions{
    ModulatorDescription{
        .id = "lfo",
        .name = "LFO",
        .hint = "Moves knobs up and down again and again.",
        .parameters = lfoParameters,
    },
    ModulatorDescription{
        .id = "envelopeFollower",
        .name = "Envelope follower",
        .hint = "Moves knobs further the harder you play.",
        .parameters = envelopeParameters,
    },
    ModulatorDescription{
        .id = "stepSequencer",
        .name = "Step sequencer",
        .hint = "Moves knobs through a pattern of steps.",
        .parameters = sequencerParameters,
    },
};

} // namespace

const ModulatorDescription& descriptionOf(ModulatorKind kind) noexcept {
    return descriptions[static_cast<std::size_t>(kind)];
}

std::optional<ModulatorKind> modulatorKindFor(std::string_view id) noexcept {
    const auto match = std::ranges::find(descriptions, id, &ModulatorDescription::id);
    return match == descriptions.end()
               ? std::nullopt
               : std::optional{static_cast<ModulatorKind>(match - descriptions.begin())};
}

double beatsOfLength(int choice) noexcept {
    const auto last = static_cast<int>(noteLengths.size()) - 1;
    return noteLengths[static_cast<std::size_t>(std::clamp(choice, 0, last))].beats;
}

} // namespace valtor::engine
