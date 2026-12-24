#pragma once

#include <filesystem>
#include <set>
#include <string>
#include <string_view>

namespace valtor::model {

/// The units and presets the user marked, kept in a file that all copies share.
class Favourites {
public:
    /// Reads the file. A missing or damaged one means no favourites.
    explicit Favourites(std::filesystem::path favouritesFile);

    [[nodiscard]] bool contains(std::string_view key) const { return keys.contains(key); }

    /// Adds or removes a key and saves. Returns false and changes nothing if
    /// that fails.
    [[nodiscard]] bool toggle(std::string_view key);

private:
    using Keys = std::set<std::string, std::less<>>;

    [[nodiscard]] Keys read() const;

    std::filesystem::path file;
    Keys keys;
};

} // namespace valtor::model
