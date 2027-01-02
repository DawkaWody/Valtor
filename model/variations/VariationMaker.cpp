#include "model/variations/VariationMaker.h"

#include "model/variations/LevelMatcher.h"
#include "model/variations/MovableControl.h"
#include "model/variations/RandomSequence.h"
#include "model/variations/SoundProbe.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <optional>
#include <utility>

namespace valtor::model {

namespace {

/// A variation moves from three to five controls, besides the level.
constexpr int fewestMoves = 3;
constexpr int moveSpread = 3;
/// More only when all other units have had their turn.
constexpr int mostMovesPerUnit = 2;
/// More than one new component at a time would hide what each of them does.
constexpr int mostNewKinds = 1;
constexpr float chanceOfSwitching = 0.75F;
constexpr int attemptsPerVariation = 6;

constexpr double silenceDb = -80.0;
/// A knob that changes less than this on its way through the reach does nothing now,
/// such as the frequency of an equaliser band without gain.
constexpr double audibleDb = 0.1;

/// Sounds that differ less than this are taken as the same. Who allows only small moves
/// expects small differences.
double distinctDb(float reach) {
    constexpr double smallest = 0.2;
    constexpr double largest = 0.5;
    constexpr double perTurn = 2.5;
    return std::clamp(perTurn * static_cast<double>(reach), smallest, largest);
}

/// Draws changes at random and judges them by their sound.
class VariationSearch {
public:
    VariationSearch(const VariationRequest& variationRequest, const std::stop_token& stopToken)
        : request(variationRequest)
        , stop(stopToken)
        , probe(request.rig, request.inputLevelDb)
        , original(probe.listenWith({}))
        , matcher(probe, original, request.limits)
        , controls(movableControls(probe.copy().units(), request.limits)) {}

    [[nodiscard]] VariationSet run() {
        VariationSet result{.original = request.rig, .variations = {}};
        if (!original.isFinite || original.normalDb < silenceDb) {
            result.problem = VariationProblem::rigIsSilent;
            return result;
        }
        if (controls.empty()) {
            result.problem = VariationProblem::nothingToChange;
            return result;
        }
        RandomSequence random{request.seed};
        const auto wanted = static_cast<std::size_t>(std::max(0, request.count));
        for (int attempt = 0; attempt < request.count * attemptsPerVariation; ++attempt) {
            if (result.variations.size() == wanted || stop.stop_requested()) {
                break;
            }
            if (auto variation = tryOnce(random)) {
                result.variations.push_back(std::move(*variation));
            }
        }
        if (result.variations.size() < wanted) {
            result.problem = VariationProblem::foundFewer;
        }
        return result;
    }

private:
    [[nodiscard]] std::optional<Variation> tryOnce(RandomSequence& random) {
        const auto changes = drawChanges(random);
        if (changes.empty() || stop.stop_requested()) {
            return std::nullopt;
        }
        auto match = matcher.match(changes);
        if (!match ||
            differenceBetween(match->sound, original) < distinctDb(request.limits.reach)) {
            return std::nullopt;
        }
        const bool isKnown = std::ranges::any_of(accepted, [this, &match](const SoundPrint& sound) {
            return differenceBetween(match->sound, sound) < distinctDb(request.limits.reach);
        });
        if (isKnown) {
            return std::nullopt;
        }
        accepted.push_back(std::move(match->sound));
        return Variation{
            .scene = request.rig.scenes.selected, .changes = std::move(match->changes)
        };
    }

    [[nodiscard]] std::vector<ControlChange> drawChanges(RandomSequence& random) {
        // Every unit gets the same chance, however many knobs it has.
        std::map<InstanceId, std::vector<std::size_t>> knobs;
        std::vector<std::size_t> switches;
        for (std::size_t i = 0; i < controls.size(); ++i) {
            (controls[i].knob == nullptr ? switches : knobs[controls[i].unit]).push_back(i);
        }

        std::vector<ControlChange> changes;
        if (!switches.empty() && random.nextShare() < chanceOfSwitching) {
            if (const auto change = tryMove(takeRandom(switches, random), random)) {
                changes.push_back(*change);
                knobs.erase(change->unit); // They would be silent, or can't be judged yet.
            }
        }
        const auto wanted =
            changes.size() + static_cast<std::size_t>(fewestMoves + random.nextIndex(moveSpread));
        int newKinds = 0;
        std::map<InstanceId, int> moves;
        while (changes.size() < wanted && !knobs.empty() && !stop.stop_requested()) {
            const auto unit =
                std::next(knobs.begin(), random.nextIndex(static_cast<int>(knobs.size())));
            const auto index = takeRandom(unit->second, random);
            if (unit->second.empty()) {
                knobs.erase(unit);
            }
            const bool isKind = controls[index].role == ControlRole::choice;
            if (isKind && newKinds == mostNewKinds) {
                continue;
            }
            if (const auto change = tryMove(index, random)) {
                changes.push_back(*change);
                newKinds += isKind ? 1 : 0;
                if (++moves[change->unit] >= mostMovesPerUnit && knobs.size() > 1) {
                    knobs.erase(change->unit);
                }
            }
        }
        return changes;
    }

    [[nodiscard]] static std::size_t
    takeRandom(std::vector<std::size_t>& indices, RandomSequence& random) {
        const auto chosen = indices.begin() + random.nextIndex(static_cast<int>(indices.size()));
        const auto index = *chosen;
        indices.erase(chosen);
        return index;
    }

    /// Returns nothing if the control can't move or can't be heard.
    [[nodiscard]] std::optional<ControlChange> tryMove(std::size_t index, RandomSequence& random) {
        const auto& control = controls[index];
        const auto change = randomMove(control, request.limits.reach, random);
        if (!change) {
            return std::nullopt;
        }
        const auto known = audible.find(index);
        if (known != audible.end()) {
            return known->second ? change : std::nullopt;
        }
        const bool isTurned =
            control.role == ControlRole::shaping || control.role == ControlRole::careful;
        const auto sound =
            probe.listenWith({isTurned ? farthestMove(control, request.limits.reach) : *change});
        const bool isAudible = differenceBetween(sound, original) > audibleDb ||
                               std::abs(sound.normalDb - original.normalDb) > audibleDb;
        audible.emplace(index, isAudible);
        return isAudible ? change : std::nullopt;
    }

    const VariationRequest& request;
    const std::stop_token& stop;
    SoundProbe probe;
    SoundPrint original;
    LevelMatcher matcher;
    std::vector<MovableControl> controls;
    /// Whether a control can be heard, once that is known.
    std::map<std::size_t, bool> audible;
    std::vector<SoundPrint> accepted;
};

/// Only what decides if variations fit.
RigSnapshot essenceOf(RigSnapshot rig) {
    rig.scenes.names.fill(std::nullopt);
    forEachUnit(rig, [](SnapshotUnit& unit) {
        auto& state = unit.state;
        for (const auto& [control, slot] : state.automation) {
            state.parameters.erase(control);
            state.isBypassed = state.isBypassed && control != UnitState::switchId;
            for (auto& [scene, settings] : state.laterScenes) {
                settings.parameters.erase(control);
                settings.isBypassed = settings.isBypassed && control != UnitState::switchId;
            }
        }
    });
    return rig;
}

} // namespace

bool VariationSet::fits(const RigSnapshot& rig) const {
    return essenceOf(original) == essenceOf(rig);
}

VariationSet makeVariations(const VariationRequest& request, const std::stop_token& stop) {
    return VariationSearch{request, stop}.run();
}

} // namespace valtor::model
