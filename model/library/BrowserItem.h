#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::model {

/// A unit or preset as the browser lists it. Texts are already translated.
struct BrowserItem {
    std::string key;
    std::string name;
    /// The kind of unit, or the folder of a preset.
    std::string group;
    std::string hint;
    std::vector<std::string> tags;
};

/// What to show. Empty texts and a missing function don't limit anything.
struct BrowserFilter {
    /// Every word has to appear somewhere in the item.
    std::string search{};
    std::string group{};
    std::string tag{};
    /// Only items whose key this accepts, for example favourites.
    std::function<bool(std::string_view)> accepts{};
};

/// The positions of all matching items, in their original order.
[[nodiscard]] std::vector<std::size_t>
matchingItems(std::span<const BrowserItem> items, const BrowserFilter& filter);

/// Every tag in use, sorted and without repeats.
[[nodiscard]] std::vector<std::string> allTags(std::span<const BrowserItem> items);

} // namespace valtor::model
