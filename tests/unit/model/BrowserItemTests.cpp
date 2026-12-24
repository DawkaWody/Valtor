#include "model/library/BrowserItem.h"

#include <catch2/catch_test_macros.hpp>

using namespace valtor::model;
using Positions = std::vector<std::size_t>;

namespace {

std::vector<BrowserItem> exampleItems() {
    return {
        {.key = "a",
         .name = "Mid-push Overdrive",
         .group = "Drive",
         .hint = "Smooth",
         .tags = {"blues"}},
        {.key = "b", .name = "Digital Delay", .group = "Delay", .hint = "Clear", .tags = {"clean"}},
        {.key = "c",
         .name = "Clean Amp",
         .group = "Amp",
         .hint = "Smooth",
         .tags = {"clean", "blues"}},
    };
}

} // namespace

TEST_CASE("The browser shows everything without a filter", "[model][browser]") {
    const auto items = exampleItems();

    CHECK(matchingItems(items, {}) == Positions{0, 1, 2});
}

TEST_CASE("Search finds all words in any text, in any order and case", "[model][browser]") {
    const auto items = exampleItems();

    CHECK(matchingItems(items, {.search = "OVERDRIVE mid"}) == Positions{0});
    CHECK(matchingItems(items, {.search = "smooth clean"}) == Positions{2});
    CHECK(matchingItems(items, {.search = "blues"}) == Positions{0, 2});
    CHECK(matchingItems(items, {.search = "  "}) == Positions{0, 1, 2});
    CHECK(matchingItems(items, {.search = "fuzz"}).empty());
}

TEST_CASE("Browser filters combine", "[model][browser]") {
    const auto items = exampleItems();

    CHECK(matchingItems(items, {.group = "Delay"}) == Positions{1});
    CHECK(matchingItems(items, {.tag = "clean"}) == Positions{1, 2});
    CHECK(matchingItems(items, {.search = "smooth", .tag = "clean"}) == Positions{2});
    CHECK(matchingItems(items, {.accepts = [](auto key) { return key == "b"; }}) == Positions{1});
}

TEST_CASE("Tags are listed once and sorted", "[model][browser]") {
    const auto items = exampleItems();

    CHECK(allTags(items) == std::vector<std::string>{"blues", "clean"});
}
