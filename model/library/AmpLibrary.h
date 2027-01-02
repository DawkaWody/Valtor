#pragma once

#include "model/library/PresetLibrary.h"
#include "model/library/SavedAmp.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::model {

/// A saved amp and its file.
struct AmpEntry {
    SavedAmp amp;
    std::filesystem::path file;

    /// Stays the same when the library is read again.
    [[nodiscard]] std::string key() const;
};

/// The user's saved amps: a folder of files that the app and every plugin copy share.
/// Nothing is remembered between calls, so changes made by other copies always show up.
class AmpLibrary {
public:
    static constexpr std::string_view fileExtension = ".valtoramp";

    explicit AmpLibrary(std::filesystem::path ampFolder);

    /// Sorted by name. Damaged files are left out.
    [[nodiscard]] std::vector<AmpEntry> amps() const;

    /// An existing amp is only replaced on request.
    [[nodiscard]] SaveResult save(const SavedAmp& amp, bool shouldReplace) const;

    /// Never replaces another amp.
    [[nodiscard]] SaveResult rename(const AmpEntry& entry, std::string_view newName) const;

    [[nodiscard]] bool remove(const AmpEntry& entry) const;

    /// The key that an amp with this name has.
    [[nodiscard]] std::string keyFor(std::string_view name) const;

private:
    /// Empty if the name can't be used.
    [[nodiscard]] std::filesystem::path fileFor(std::string_view name) const;

    std::filesystem::path root;
};

} // namespace valtor::model
