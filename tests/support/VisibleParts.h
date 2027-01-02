#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <iterator>
#include <vector>

namespace valtor::tests {

/// All parts of this kind that the user can see now, also inside panels.
template <typename Part>
[[nodiscard]] std::vector<Part*> visibleParts(const juce::Component& parent) {
    std::vector<Part*> parts;
    for (auto* child : parent.getChildren()) {
        if (!child->isVisible()) {
            continue;
        }
        if (auto* part = dynamic_cast<Part*>(child)) {
            parts.push_back(part);
        } else {
            std::ranges::copy(visibleParts<Part>(*child), std::back_inserter(parts));
        }
    }
    return parts;
}

} // namespace valtor::tests
