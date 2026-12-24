#include "model/library/Favourites.h"

#include "model/library/TextFile.h"

#include <nlohmann/json.hpp>

namespace valtor::model {

namespace {

using Json = nlohmann::json;

constexpr int currentFormatVersion = 1;
constexpr auto formatVersionKey = "formatVersion";
constexpr auto favouritesKey = "favourites";

} // namespace

Favourites::Favourites(std::filesystem::path favouritesFile)
    : file(std::move(favouritesFile))
    , keys(read()) {}

bool Favourites::toggle(std::string_view key) {
    auto changed = read(); // Another copy may have saved since.
    if (const auto existing = keys.find(key); existing != keys.end()) {
        changed.erase(*existing);
    } else {
        changed.emplace(key);
    }
    const Json json{{formatVersionKey, currentFormatVersion}, {favouritesKey, changed}};
    if (!writeTextFile(file, json.dump(2, ' ', false, Json::error_handler_t::replace))) {
        return false;
    }
    keys = std::move(changed);
    return true;
}

Favourites::Keys Favourites::read() const {
    Keys result;
    const auto text = readTextFile(file);
    const auto json = text ? Json::parse(*text, nullptr, false) : Json{};
    if (!json.is_object()) {
        return result;
    }
    const auto list = json.find(favouritesKey);
    if (list == json.end() || !list->is_array()) {
        return result;
    }
    for (const auto& key : *list) {
        if (key.is_string()) {
            result.insert(key.get<std::string>());
        }
    }
    return result;
}

} // namespace valtor::model
