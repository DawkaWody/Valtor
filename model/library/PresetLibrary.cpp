#include "model/library/PresetLibrary.h"

#include "model/library/BuiltInPresets.h"
#include "model/library/TextFile.h"
#include "model/library/Utf8Path.h"

#include <algorithm>
#include <system_error>
#include <tuple>

namespace valtor::model {

namespace fs = std::filesystem;

namespace {

void readFolder(const fs::path& path, const std::string& name, std::vector<PresetEntry>& result) {
    std::error_code error;
    for (fs::directory_iterator file{path, error}, end; !error && file != end;
         file.increment(error)) {
        if (file->path().extension() != PresetLibrary::fileExtension) {
            continue;
        }
        const auto text = readTextFile(file->path());
        if (auto preset = text ? presetFromJson(*text) : std::nullopt) {
            result.push_back({.preset = std::move(*preset), .folder = name, .file = file->path()});
        }
    }
}

} // namespace

std::string PresetEntry::key() const {
    return isBuiltIn() ? "builtIn/" + preset.name : "user/" + folder + "/" + toUtf8(file.stem());
}

PresetLibrary::PresetLibrary(fs::path presetFolder)
    : root(std::move(presetFolder)) {}

std::vector<PresetEntry> PresetLibrary::presets() const {
    std::vector<PresetEntry> users;
    readFolder(root, {}, users);
    std::error_code error;
    for (fs::directory_iterator entry{root, error}, end; !error && entry != end;
         entry.increment(error)) {
        std::error_code ignored;
        if (entry->is_directory(ignored)) {
            readFolder(entry->path(), toUtf8(entry->path().filename()), users);
        }
    }
    std::ranges::sort(users, {}, [](const PresetEntry& entry) {
        return std::tie(entry.folder, entry.preset.name, entry.file);
    });

    std::vector<PresetEntry> result;
    for (auto& preset : builtInPresets()) {
        result.push_back({.preset = std::move(preset), .folder = {}, .file = {}});
    }
    std::ranges::move(users, std::back_inserter(result));
    return result;
}

SaveResult
PresetLibrary::save(const Preset& preset, std::string_view folder, bool shouldReplace) const {
    const auto name = safeFileName(preset.name);
    const auto folderName = safeFileName(folder);
    if (name.empty() || (folderName.empty() && !folder.empty())) {
        return SaveResult::unusableName;
    }
    const auto file =
        root / pathFromUtf8(folderName) / pathFromUtf8(name + std::string{fileExtension});
    std::error_code error;
    if (!shouldReplace && fs::exists(file, error)) {
        return SaveResult::alreadyExists;
    }
    return writeTextFile(file, toJson(preset)) ? SaveResult::saved : SaveResult::failed;
}

bool PresetLibrary::remove(const PresetEntry& entry) const {
    std::error_code error;
    return !entry.isBuiltIn() && fs::remove(entry.file, error);
}

SaveResult PresetLibrary::import(const fs::path& file) const {
    const auto text = readTextFile(file);
    const auto preset = text ? presetFromJson(*text) : std::nullopt;
    return preset ? save(*preset, {}, false) : SaveResult::failed;
}

} // namespace valtor::model
