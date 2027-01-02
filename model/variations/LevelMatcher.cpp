#include "model/variations/LevelMatcher.h"

#include "engine/core/ParameterPosition.h"
#include "model/variations/ControlRole.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <ranges>
#include <utility>

namespace valtor::model {

namespace {

/// Differences up to this can't be told from a change of the sound.
constexpr double goodEnoughDb = 0.5;
constexpr double largestErrorDb = 1.0;
/// Where loud notes stick out much more than before, a level that is safe for them leaves
/// normal playing too quiet.
constexpr double largestLossDb = 3.0;
constexpr int maximumRounds = 4;
/// Rigs with more level knobs than this could try for too long.
constexpr std::size_t maximumGroups = 2;
/// What a whole turn of a knob without decibels does, as a first guess.
constexpr double guessedDbPerTurn = 40.0;
/// How many dB the sound may follow a level knob by one. An amp that distorts follows less.
constexpr double smallestEffect = 0.15;
constexpr double largestEffect = 3.0;

ControlChange movedBy(ControlChange level, double amountDb) {
    const auto& knob = *level.knob;
    const double dbPerTurn = knob.unitOfMeasure == "dB"
                                 ? static_cast<double>(knob.maximum - knob.minimum)
                                 : guessedDbPerTurn;
    const double position =
        static_cast<double>(engine::positionOfValue(knob, level.before)) + amountDb / dbPerTurn;
    level.after = engine::valueAtPosition(knob, static_cast<float>(position));
    return level;
}

bool isTooQuiet(const SoundPrint& sound, const SoundPrint& original) {
    return sound.normalDb < original.normalDb - largestLossDb;
}

/// Whether a unit is still on after the changes.
bool staysOn(InstanceId unit, const std::vector<ControlChange>& changes) {
    return std::ranges::none_of(changes, [unit](const ControlChange& change) {
        return change.unit == unit && change.knob == nullptr;
    });
}

} // namespace

LevelMatcher::LevelMatcher(
    SoundProbe& soundProbe, SoundPrint originalSound, const VariationLimits& limits
)
    : probe(soundProbe)
    , original(std::move(originalSound)) {
    const auto layout = probe.copy().layout();
    for (const auto& split : std::views::reverse(layout.splits)) {
        addSeries(split.after, limits);
        Group both;
        for (const auto& path : split.paths) {
            for (const auto& unit : std::views::reverse(path.units)) {
                if (const auto level = levelKnobOf(unit, limits)) {
                    both.push_back(*level);
                    break;
                }
            }
        }
        if (both.size() == split.paths.size()) {
            groups.push_back(both);
        }
    }
    addSeries(layout.start, limits);
    groups.resize(std::min(groups.size(), maximumGroups));
}

void LevelMatcher::addSeries(const std::vector<UnitInfo>& series, const VariationLimits& limits) {
    for (const auto& unit : std::views::reverse(series)) {
        if (const auto level = levelKnobOf(unit, limits)) {
            groups.push_back({*level});
        }
    }
}

std::optional<ControlChange>
LevelMatcher::levelKnobOf(const UnitInfo& unit, const VariationLimits& limits) {
    if (unit.isBypassed || limits.lockedUnits.contains(unit.instanceId)) {
        return std::nullopt;
    }
    const auto knobs = unit.description->parameters;
    for (const auto i : outputLevelsOf(*unit.description)) {
        if (unit.automationSlots[i] == engine::noAutomationSlot) {
            return ControlChange{
                .unit = unit.instanceId,
                .control = static_cast<int>(i),
                .knob = &knobs[i],
                .before = unit.parameters[i],
                .after = unit.parameters[i],
            };
        }
    }
    return std::nullopt;
}

std::vector<ControlChange> LevelMatcher::moved(const Group& group, double amountDb) {
    std::vector<ControlChange> changes;
    for (const auto& level : group) {
        changes.push_back(movedBy(level, amountDb));
    }
    return changes;
}

std::optional<LevelMatcher::Match> LevelMatcher::match(const std::vector<ControlChange>& changes) {
    const auto sound = probe.listenWith(changes);
    if (!sound.isFinite) {
        return std::nullopt;
    }
    if (std::abs(excessLoudness(sound, original)) <= goodEnoughDb) {
        return isTooQuiet(sound, original)
                   ? std::nullopt
                   : std::optional{Match{.changes = changes, .sound = sound}};
    }
    for (const auto& group : groups) {
        const bool canBeUsed = std::ranges::all_of(group, [&changes](const ControlChange& level) {
            return staysOn(level.unit, changes);
        });
        if (!canBeUsed) {
            continue;
        }
        if (auto matched = matchWith(group, changes, sound)) {
            return matched;
        }
    }
    if (std::abs(excessLoudness(sound, original)) <= largestErrorDb &&
        !isTooQuiet(sound, original)) {
        return Match{.changes = changes, .sound = sound};
    }
    return std::nullopt;
}

std::optional<LevelMatcher::Match> LevelMatcher::matchWith(
    const Group& group, const std::vector<ControlChange>& changes, const SoundPrint& sound
) {
    double amount = 0.0;
    double excess = excessLoudness(sound, original);
    double effect = 1.0;
    for (int round = 0; round < maximumRounds; ++round) {
        const double nextAmount = amount - excess / effect;
        Match result{.changes = changes, .sound = {}};
        std::ranges::copy(moved(group, nextAmount), std::back_inserter(result.changes));
        result.sound = probe.listenWith(result.changes);
        if (!result.sound.isFinite) {
            return std::nullopt;
        }
        const double nextExcess = excessLoudness(result.sound, original);
        if (std::abs(nextExcess) <= goodEnoughDb) {
            return isTooQuiet(result.sound, original) ? std::nullopt : std::optional{result};
        }
        effect = std::clamp(
            (nextExcess - excess) / (nextAmount - amount), smallestEffect, largestEffect
        );
        amount = nextAmount;
        excess = nextExcess;
    }
    return std::nullopt;
}

} // namespace valtor::model
