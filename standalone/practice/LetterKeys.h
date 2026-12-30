#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace valtor::standalone {

/// Runs shortcuts that are a single letter. A key that is held down counts once.
class LetterKeys {
public:
    /// Passes the letter on in lower case, unless Ctrl or Alt is held. The function
    /// returns whether it is a shortcut, and so does this one.
    [[nodiscard]] bool
    handle(const juce::KeyPress& key, const std::function<bool(juce::juce_wchar)>& run);

    /// Call this regularly. It notices when a key was released.
    void update();

private:
    int heldKey = 0;
};

} // namespace valtor::standalone
