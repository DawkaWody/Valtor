#include "ui/chain/ChainLayout.h"

#include <algorithm>
#include <cstdlib>

namespace valtor::ui {

namespace {

constexpr int tileWidth = 124;
constexpr int mixWidth = 84;
constexpr int gapWidth = 8;
constexpr int tilePitch = tileWidth + gapWidth;
constexpr int pathGap = 6;
constexpr int minimumHeight = 60;
/// Room for the line that branches off, and for dropping a unit beside a split.
constexpr int forkWidth = 24;
constexpr int lineThickness = 2;
constexpr int markerWidth = 3;

int widthOf(const std::vector<model::UnitInfo>& units) {
    return static_cast<int>(units.size()) * tilePitch;
}

} // namespace

ChainLayout::ChainLayout(
    const engine::Routing<model::UnitInfo>& rig, juce::Rectangle<int> minimumBounds
) {
    // Before the strip has a size, the arrow keys need to work already.
    const int height = juce::jmax(minimumHeight, minimumBounds.getHeight());
    const int numSplits = static_cast<int>(rig.splits.size());
    int x = 0;
    for (int i = 0; i <= numSplits; ++i) {
        const auto& series = *rig.seriesAt({0, i});
        const bool isLast = i == numSplits;
        int width = juce::jmax(forkWidth, widthOf(series));
        totalWidth = x + width;
        if (isLast) { // The line goes on to the edge.
            width = juce::jmax(width, minimumBounds.getWidth() - x);
        }
        addSeries(series, {0, i}, {x, 0, width, height});
        x += width;
        if (!isLast) {
            x += addSplit(rig.splits[static_cast<std::size_t>(i)], i, x, height);
        }
    }
}

void ChainLayout::addSeries(
    const std::vector<model::UnitInfo>& units, engine::Place place, juce::Rectangle<int> area
) {
    addHorizontalLine(area.getX(), area.getRight(), area.getCentreY());
    const auto tileCentre = [&area](int index) {
        return area.getX() + index * tilePitch + tileWidth / 2;
    };
    const int count = static_cast<int>(units.size());
    for (int i = 0; i <= count; ++i) {
        const int left = i == 0 ? area.getX() : tileCentre(i - 1);
        const int right = i == count ? area.getRight() : tileCentre(i);
        const int markerX = juce::jmax(0, area.getX() + i * tilePitch - gapWidth / 2);
        place.index = i;
        gaps.push_back({
            .place = place,
            .marker = area.withX(markerX).withWidth(markerWidth),
            .zone = area.withLeft(left).withRight(right),
        });
        if (i < count) {
            allTiles.push_back({
                .id = units[static_cast<std::size_t>(i)].instanceId,
                .bounds = area.withX(area.getX() + i * tilePitch).withWidth(tileWidth),
                .split = place.path ? std::optional{place.split} : std::nullopt,
            });
        }
    }
}

int ChainLayout::addSplit(
    const engine::Split<model::UnitInfo>& split, int index, int x, int height
) {
    const int rowHeight = (height - pathGap) / engine::numParallelPaths;
    int unitsWidth = 0;
    for (const auto& path : split.paths) {
        unitsWidth = juce::jmax(unitsWidth, widthOf(path.units));
    }
    // An empty path still needs a place to drop the first unit.
    unitsWidth = juce::jmax(unitsWidth, tilePitch);
    const int width = forkWidth + unitsWidth + mixWidth + forkWidth;
    const int forkX = x + forkWidth / 2;
    const int mergeX = x + width - forkWidth / 2;

    for (int path = 0; path < engine::numParallelPaths; ++path) {
        const auto& [units, mix] = split.paths[static_cast<std::size_t>(path)];
        const juce::Rectangle<int> row{
            x + forkWidth, path * (rowHeight + pathGap), unitsWidth, rowHeight
        };
        addHorizontalLine(forkX, row.getX(), row.getCentreY());
        addSeries(units, {0, index, path}, row);
        addHorizontalLine(row.getRight(), mergeX, row.getCentreY());
        allTiles.push_back({
            .id = mix.instanceId,
            .bounds = row.withX(row.getRight()).withWidth(mixWidth),
            .split = index,
        });
    }

    const int top = rowHeight / 2 - lineThickness / 2;
    const int bottom = rowHeight + pathGap + rowHeight / 2 + lineThickness / 2;
    addHorizontalLine(x, forkX, height / 2);
    addHorizontalLine(mergeX, x + width, height / 2);
    allLines.emplace_back(forkX, top, lineThickness, bottom - top);
    allLines.emplace_back(mergeX - lineThickness, top, lineThickness, bottom - top);
    return width;
}

void ChainLayout::addHorizontalLine(int left, int right, int y) {
    allLines.emplace_back(left, y - lineThickness / 2, right - left, lineThickness);
}

const ChainLayout::Gap& ChainLayout::gapAt(juce::Point<int> point) const {
    const auto distance = [point](const Gap& gap) {
        return gap.zone.getConstrainedPoint(point).getDistanceSquaredFrom(point);
    };
    return *std::ranges::min_element(gaps, {}, distance);
}

std::optional<model::InstanceId>
ChainLayout::neighbour(model::InstanceId id, Direction direction) const {
    const auto from = std::ranges::find(allTiles, id, &Tile::id);
    if (from == allTiles.end()) {
        return std::nullopt;
    }
    const bool isSideways = direction == Direction::left || direction == Direction::right;
    const bool isForward = direction == Direction::right || direction == Direction::down;

    const Tile* nearest = nullptr;
    int smallestDistance = 0;
    for (const auto& tile : allTiles) {
        const auto offset = tile.bounds.getCentre() - from->bounds.getCentre();
        const int step = isSideways ? offset.x : offset.y;
        const bool isAhead = isForward ? step > 0 : step < 0;
        const bool isSameRow =
            tile.bounds.getVerticalRange().intersects(from->bounds.getVerticalRange());
        const bool isReachable = isSideways ? isSameRow : tile.split && tile.split == from->split;
        const int distance = std::abs(offset.x);
        if (isAhead && isReachable && (nearest == nullptr || distance < smallestDistance)) {
            nearest = &tile;
            smallestDistance = distance;
        }
    }
    return nearest == nullptr ? std::nullopt : std::optional{nearest->id};
}

std::optional<engine::Place> placeTowards(
    const engine::Routing<model::UnitInfo>& rig, const engine::Place& from, Direction direction
) {
    using engine::Place;
    const auto endOf = [&rig](Place place) -> std::optional<Place> {
        const auto* series = rig.seriesAt(place);
        if (series == nullptr) {
            return std::nullopt;
        }
        place.index = static_cast<int>(series->size());
        return place;
    };
    constexpr int upperPath = 0;
    constexpr int lowerPath = 1;

    switch (direction) {
    case Direction::left:
        if (from.index > 0) {
            return Place{from.index - 1, from.split, from.path};
        }
        return from.path ? endOf({0, from.split}) : endOf({0, from.split - 1, upperPath});
    case Direction::right: {
        const auto end = endOf(from);
        if (end && from.index + 1 < end->index) {
            return Place{from.index + 1, from.split, from.path};
        }
        const Place next = from.path ? Place{0, from.split + 1} : Place{0, from.split, upperPath};
        return rig.seriesAt(next) != nullptr ? std::optional{next} : std::nullopt;
    }
    case Direction::up:
    case Direction::down: {
        const int target = direction == Direction::up ? upperPath : lowerPath;
        if (!from.path || *from.path == target) {
            return std::nullopt;
        }
        auto place = endOf({0, from.split, target});
        if (place) {
            place->index = juce::jmin(place->index, from.index);
        }
        return place;
    }
    }
    jassertfalse;
    return std::nullopt;
}

} // namespace valtor::ui
