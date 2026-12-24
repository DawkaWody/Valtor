#pragma once

#include "model/rig/RigController.h"

#include <juce_graphics/juce_graphics.h>

#include <optional>
#include <vector>

namespace valtor::ui {

enum class Direction { left, right, up, down };

/// Calculates where everything in the chain strip goes: units in series use the
/// full height, and the two paths of a split share it.
class ChainLayout {
public:
    struct Tile {
        model::InstanceId id;
        juce::Rectangle<int> bounds;
        /// The split whose paths the tile is on, or nothing in a series.
        std::optional<int> split;
    };

    /// A place where a unit can be dropped.
    struct Gap {
        engine::Place place;
        juce::Rectangle<int> marker;
        /// Dropping anywhere in here means this gap.
        juce::Rectangle<int> zone;
    };

    ChainLayout() = default;
    ChainLayout(const engine::Routing<model::UnitInfo>& rig, juce::Rectangle<int> minimumBounds);

    /// In the same order as the units of the rig.
    [[nodiscard]] const std::vector<Tile>& tiles() const { return allTiles; }

    /// The signal lines behind the tiles.
    [[nodiscard]] const std::vector<juce::Rectangle<int>>& lines() const { return allLines; }

    [[nodiscard]] int width() const { return totalWidth; }

    [[nodiscard]] const Gap& gapAt(juce::Point<int> point) const;

    /// The next tile for the arrow keys, or nothing at the edge.
    [[nodiscard]] std::optional<model::InstanceId>
    neighbour(model::InstanceId id, Direction direction) const;

private:
    void addSeries(
        const std::vector<model::UnitInfo>& units, engine::Place place, juce::Rectangle<int> area
    );
    int addSplit(const engine::Split<model::UnitInfo>& split, int index, int x, int height);
    void addHorizontalLine(int left, int right, int y);

    std::vector<Tile> allTiles;
    std::vector<Gap> gaps;
    std::vector<juce::Rectangle<int>> allLines;
    int totalWidth = 0;
};

/// Where a unit goes when it is moved one step with the keyboard. Moving past
/// the end of a series enters the upper path of the next split, and moving past
/// the end of a path leaves the split. Up and down change the path.
[[nodiscard]] std::optional<engine::Place> placeTowards(
    const engine::Routing<model::UnitInfo>& rig, const engine::Place& from, Direction direction
);

} // namespace valtor::ui
