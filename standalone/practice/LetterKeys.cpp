#include "standalone/practice/LetterKeys.h"

namespace valtor::standalone {

bool LetterKeys::handle(
    const juce::KeyPress& key, const std::function<bool(juce::juce_wchar)>& run
) {
    const auto modifiers = key.getModifiers();
    if (modifiers.isCtrlDown() || modifiers.isAltDown() || modifiers.isCommandDown()) {
        return false;
    }
    const int code = key.getKeyCode();
    if (code == heldKey && juce::KeyPress::isKeyCurrentlyDown(code)) {
        return true; // The keyboard repeats a key that is held down.
    }
    if (!run(juce::CharacterFunctions::toLowerCase(static_cast<juce::juce_wchar>(code)))) {
        return false;
    }
    heldKey = code;
    return true;
}

void LetterKeys::update() {
    if (heldKey != 0 && !juce::KeyPress::isKeyCurrentlyDown(heldKey)) {
        heldKey = 0;
    }
}

} // namespace valtor::standalone
