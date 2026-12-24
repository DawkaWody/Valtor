#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace valtor::model {

/// Reads a small text file. Returns nothing if it is missing or larger than any
/// file Valtor writes.
[[nodiscard]] std::optional<std::string> readTextFile(const std::filesystem::path& file);

/// Writes to a temporary file and then replaces the original, so a crash never
/// leaves half a file. Creates missing folders. Returns false on failure.
[[nodiscard]] bool writeTextFile(const std::filesystem::path& file, std::string_view text);

/// Makes a file name that Linux and Windows both accept. The result has no
/// extension and is empty if nothing usable is left.
[[nodiscard]] std::string safeFileName(std::string_view name);

} // namespace valtor::model
