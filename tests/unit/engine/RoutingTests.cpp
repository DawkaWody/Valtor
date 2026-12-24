#include "engine/core/Routing.h"

#include <catch2/catch_test_macros.hpp>

using namespace valtor::engine;

namespace {

/// 1, then 2 and 3 beside 4, then 5. The mixes are 20 and 40.
Routing<int> exampleRouting() {
    Routing<int> routing{1};
    Split<int> split;
    split.paths[0] = {.units = {2, 3}, .mix = 20};
    split.paths[1] = {.units = {4}, .mix = 40};
    split.after = {5};
    routing.splits.push_back(split);
    return routing;
}

} // namespace

TEST_CASE("Routing visits every unit in playing order", "[engine][core]") {
    const auto routing = exampleRouting();

    std::vector<int> visited;
    forEachUnit(routing, [&visited](int unit) { visited.push_back(unit); });

    CHECK(visited == std::vector{1, 2, 3, 20, 4, 40, 5});
}

TEST_CASE("Routing finds the place of a unit", "[engine][core]") {
    const auto routing = exampleRouting();
    const auto placeOf = [&routing](int wanted) {
        return routing.placeOf([wanted](int unit) { return unit == wanted; });
    };

    CHECK(placeOf(1) == Place{0});
    CHECK(placeOf(3) == Place{1, 0, 0});
    CHECK(placeOf(4) == Place{0, 0, 1});
    CHECK(placeOf(5) == Place{0, 1});
    CHECK_FALSE(placeOf(20).has_value());
}

TEST_CASE("Routing has no series at places that do not exist", "[engine][core]") {
    const auto routing = exampleRouting();

    CHECK(routing.seriesAt({0, 1}) != nullptr);
    CHECK(routing.seriesAt({0, 2}) == nullptr);
    CHECK(routing.seriesAt({0, -1}) == nullptr);
    CHECK(routing.seriesAt({0, 1, 0}) == nullptr);
    CHECK(routing.seriesAt({0, 0, 2}) == nullptr);
}

TEST_CASE("Routing keeps its shape when units are converted or left out", "[engine][core]") {
    const auto withoutOdd = convertRouting<int>(
        exampleRouting(),
        [](int unit) { return unit % 2 == 0 ? std::optional{unit * 10} : std::nullopt; },
        [](int mix, int path) { return mix + path; }
    );

    CHECK(withoutOdd.start.empty());
    REQUIRE(withoutOdd.splits.size() == 1);
    CHECK(withoutOdd.splits[0].paths[0] == ParallelPath<int>{.units = {20}, .mix = 20});
    CHECK(withoutOdd.splits[0].paths[1] == ParallelPath<int>{.units = {40}, .mix = 41});
    CHECK(withoutOdd.splits[0].after.empty());
}
