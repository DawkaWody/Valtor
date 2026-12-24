#pragma once

#include "model/library/Preset.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::model {

/// A preset and where it is kept.
struct PresetEntry {
    Preset preset;
    /// The user's folder, or empty for presets outside any folder.
    std::string folder;
    /// Empty for presets that come with Valtor.
    std::filesystem::path file;

    [[nodiscard]] bool isBuiltIn() const { return file.empty(); }

    /// Stays the same when the library is read again.
    [[nodiscard]] std::string key() const;
};

enum class SaveResult {
    saved,
    alreadyExists,
    unusableName,
    failed,
};

/// The built-in presets and a folder of files that the app and every plugin
/// copy share. Nothing is remembered between calls, so changes made by other
/// copies always show up.
class PresetLibrary {
public:
    static constexpr std::string_view fileExtension = ".valtorpreset";

    explicit PresetLibrary(std::filesystem::path presetFolder);

    /// Built-in presets first, then the user's by folder and name. Damaged files
    /// are left out.
    [[nodiscard]] std::vector<PresetEntry> presets() const;

    /// Saves a preset of the user. An existing one is only replaced on request.
    [[nodiscard]] SaveResult
    save(const Preset& preset, std::string_view folder, bool shouldReplace) const;

    /// Deletes a preset of the user. Built-in presets stay.
    [[nodiscard]] bool remove(const PresetEntry& entry) const;

    /// Copies a preset file from elsewhere into the library.
    [[nodiscard]] SaveResult import(const std::filesystem::path& file) const;

private:
    std::filesystem::path root;
};

} // namespace valtor::model
