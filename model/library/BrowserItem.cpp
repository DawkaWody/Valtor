#include "model/library/BrowserItem.h"

#include <algorithm>
#include <set>
#include <sstream>

namespace valtor::model {

namespace {

/// Only changes English letters, which is enough to find names typed in lower case.
std::string lowerCase(std::string_view text) {
    std::string result{text};
    for (char& letter : result) {
        if (letter >= 'A' && letter <= 'Z') {
            letter = static_cast<char>(letter - 'A' + 'a');
        }
    }
    return result;
}

bool matchesSearch(const BrowserItem& item, const std::string& search) {
    // The line breaks keep a word from matching across two texts.
    std::string text = item.name + '\n' + item.group + '\n' + item.hint;
    for (const auto& tag : item.tags) {
        text += '\n' + tag;
    }
    text = lowerCase(text);

    std::istringstream words{lowerCase(search)};
    std::string word;
    while (words >> word) {
        if (text.find(word) == std::string::npos) {
            return false;
        }
    }
    return true;
}

} // namespace

std::vector<std::size_t>
matchingItems(std::span<const BrowserItem> items, const BrowserFilter& filter) {
    std::vector<std::size_t> result;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto& item = items[i];
        const bool hasGroup = filter.group.empty() || item.group == filter.group;
        const bool hasTag =
            filter.tag.empty() || std::ranges::find(item.tags, filter.tag) != item.tags.end();
        const bool isAccepted = !filter.accepts || filter.accepts(item.key);
        if (hasGroup && hasTag && isAccepted && matchesSearch(item, filter.search)) {
            result.push_back(i);
        }
    }
    return result;
}

std::vector<std::string> allTags(std::span<const BrowserItem> items) {
    std::set<std::string> tags;
    for (const auto& item : items) {
        tags.insert(item.tags.begin(), item.tags.end());
    }
    return {tags.begin(), tags.end()};
}

} // namespace valtor::model
