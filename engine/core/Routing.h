#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

namespace valtor::engine {

inline constexpr int numParallelPaths = 2;

/// Where a unit is, or where it will go.
struct Place {
    /// A plain number is a place in the series at the beginning of the rig.
    Place(int unitIndex = 0) noexcept // NOLINT(google-explicit-constructor)
        : index(unitIndex) {}

    Place(int unitIndex, int splitIndex, std::optional<int> pathIndex = std::nullopt) noexcept
        : index(unitIndex)
        , split(splitIndex)
        , path(pathIndex) {}

    /// Position within its series or path.
    int index;
    /// The number of splits before this place.
    int split = 0;
    /// The path of that next split, or nothing for the series before it.
    std::optional<int> path;

    [[nodiscard]] bool isInSameSeriesAs(const Place& other) const noexcept {
        return split == other.split && path == other.path;
    }

    bool operator==(const Place&) const = default;
};

/// One of the paths of a split.
template <typename UnitType>
struct ParallelPath {
    std::vector<UnitType> units;
    /// Sets the level and pan at the end of the path.
    UnitType mix{};

    bool operator==(const ParallelPath&) const = default;
};

/// Two paths that get the same sound and are added together again.
template <typename UnitType>
struct Split {
    std::array<ParallelPath<UnitType>, numParallelPaths> paths;
    /// The series that follows, up to the next split or the end.
    std::vector<UnitType> after;

    bool operator==(const Split&) const = default;
};

/// How the units of a rig are connected: a series that can split into two paths
/// and merge again, any number of times.
///
/// Playing, saving, undo and the interface all use this shape, each with its own
/// kind of unit. Code that only needs every unit uses forEachUnit(), so a freer
/// shape can replace this one later.
template <typename UnitType>
struct Routing {
    Routing() = default;

    /// A plain list is a rig without splits.
    Routing(std::initializer_list<UnitType> units)
        : start(units) {}

    std::vector<UnitType> start;
    std::vector<Split<UnitType>> splits;

    /// The units before, after or on a path of a split, or nothing if there is
    /// no such place. The index doesn't matter.
    [[nodiscard]] std::vector<UnitType>* seriesAt(const Place& place) {
        // The series is part of this object, which can be changed here.
        return const_cast<std::vector<UnitType>*>(std::as_const(*this).seriesAt(place));
    }

    [[nodiscard]] const std::vector<UnitType>* seriesAt(const Place& place) const {
        const auto split = static_cast<std::size_t>(place.split);
        if (place.split < 0 || split > splits.size()) {
            return nullptr;
        }
        if (!place.path) {
            return split == 0 ? &start : &splits[split - 1].after;
        }
        if (split == splits.size() || *place.path < 0 || *place.path >= numParallelPaths) {
            return nullptr;
        }
        return &splits[split].paths[static_cast<std::size_t>(*place.path)].units;
    }

    /// Finds the first unit that matches. The mix of a path has no place.
    template <typename Predicate>
    [[nodiscard]] std::optional<Place> placeOf(const Predicate& isMatch) const {
        for (int split = 0; split <= static_cast<int>(splits.size()); ++split) {
            for (const std::optional<int> path :
                 {std::optional<int>{}, std::optional{0}, std::optional{1}}) {
                const auto* series = seriesAt({0, split, path});
                if (series == nullptr) {
                    continue;
                }
                const auto match = std::ranges::find_if(*series, isMatch);
                if (match != series->end()) {
                    return Place{static_cast<int>(match - series->begin()), split, path};
                }
            }
        }
        return std::nullopt;
    }

    bool operator==(const Routing&) const = default;
};

/// Calls a function with every unit in playing order. The mix of a path comes
/// after its units.
// NOLINTBEGIN(misc-const-correctness): the caller decides if the units can change.
template <typename RoutingType, typename Function>
void forEachUnit(RoutingType& routing, Function&& function) {
    for (auto& unit : routing.start) {
        function(unit);
    }
    for (auto& split : routing.splits) {
        for (auto& path : split.paths) {
            for (auto& unit : path.units) {
                function(unit);
            }
            function(path.mix);
        }
        for (auto& unit : split.after) {
            function(unit);
        }
    }
}

// NOLINTEND(misc-const-correctness)

/// The same connections with units of another kind. The first function converts
/// a unit and may return nothing to leave it out. The second converts the mix of
/// a path and also gets the position of the path.
template <typename Result, typename UnitType, typename ConvertUnit, typename ConvertMix>
[[nodiscard]] Routing<Result> convertRouting(
    const Routing<UnitType>& routing, ConvertUnit&& convertUnit, ConvertMix&& convertMix
) {
    const auto convertSeries = [&convertUnit](const std::vector<UnitType>& units) {
        std::vector<Result> result;
        for (const auto& unit : units) {
            if (std::optional<Result> converted = convertUnit(unit)) {
                result.push_back(std::move(*converted));
            }
        }
        return result;
    };

    Routing<Result> result;
    result.start = convertSeries(routing.start);
    for (const auto& split : routing.splits) {
        Split<Result> converted;
        for (std::size_t path = 0; path < split.paths.size(); ++path) {
            converted.paths[path].units = convertSeries(split.paths[path].units);
            converted.paths[path].mix = convertMix(split.paths[path].mix, static_cast<int>(path));
        }
        converted.after = convertSeries(split.after);
        result.splits.push_back(std::move(converted));
    }
    return result;
}

} // namespace valtor::engine
