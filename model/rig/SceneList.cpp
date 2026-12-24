#include "model/rig/SceneList.h"

#include <cstddef>

namespace valtor::model {

namespace {

constexpr std::size_t maximumNameBytes = 80;

/// Whether a byte continues a character that an earlier byte started.
bool isContinuation(char byte) {
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

bool isControlCharacter(char byte) {
    const auto code = static_cast<unsigned char>(byte);
    return code < 0x20U || code == 0x7FU;
}

} // namespace

bool SceneList::isUsed(int scene) const {
    return scene >= 0 && scene < engine::numScenes &&
           names[static_cast<std::size_t>(scene)].has_value();
}

std::string cleanSceneName(std::string_view name) {
    std::string clean{name};
    std::erase_if(clean, isControlCharacter);
    if (clean.size() > maximumNameBytes) {
        std::size_t end = maximumNameBytes;
        while (end > 0 && isContinuation(clean[end])) {
            --end;
        }
        clean.resize(end);
    }
    return clean;
}

} // namespace valtor::model
