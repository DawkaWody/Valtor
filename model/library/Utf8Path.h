#pragma once

#include <filesystem>
#include <string>

namespace valtor::model {

// Text is UTF-8 everywhere in Valtor. On Windows, a plain std::string would be
// read in the system's old code page instead.

[[nodiscard]] inline std::filesystem::path pathFromUtf8(const std::string& text) {
    return std::u8string{text.begin(), text.end()};
}

[[nodiscard]] inline std::string toUtf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

} // namespace valtor::model
