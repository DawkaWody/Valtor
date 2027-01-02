#pragma once

#include "model/variations/SoundProbe.h"
#include "model/variations/Variation.h"

#include <optional>
#include <vector>

namespace valtor::model {

/// Makes a changed rig as loud as the original with the level knobs it already has,
/// starting with the one nearest to the end, which changes nothing but the level.
class LevelMatcher {
public:
    /// The limits say which units must be left alone.
    LevelMatcher(SoundProbe& soundProbe, SoundPrint originalSound, const VariationLimits& limits);

    struct Match {
        /// The given changes and those of the level knobs.
        std::vector<ControlChange> changes;
        SoundPrint sound;
    };

    /// Returns nothing if the sound can't be made about equally loud.
    [[nodiscard]] std::optional<Match> match(const std::vector<ControlChange>& changes);

private:
    /// Level knobs that are moved together: one in the series, or one in each path.
    using Group = std::vector<ControlChange>;

    void addSeries(const std::vector<UnitInfo>& series, const VariationLimits& limits);
    [[nodiscard]] static std::optional<ControlChange>
    levelKnobOf(const UnitInfo& unit, const VariationLimits& limits);
    [[nodiscard]] static std::vector<ControlChange> moved(const Group& group, double amountDb);
    [[nodiscard]] std::optional<Match> matchWith(
        const Group& group, const std::vector<ControlChange>& changes, const SoundPrint& sound
    );

    SoundProbe& probe;
    SoundPrint original;
    std::vector<Group> groups;
};

} // namespace valtor::model
