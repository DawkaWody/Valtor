#include "model/library/AmpLibrary.h"

#include "model/library/TextFile.h"
#include "model/library/Utf8Path.h"

#include <algorithm>
#include <system_error>
#include <tuple>
#include <utility>

namespace valtor::model {

namespace fs = std::filesystem;

std::string AmpEntry::key() const {
    return toUtf8(file.stem());
}

AmpLibrary::AmpLibrary(fs::path ampFolder)
    : root(std::move(ampFolder)) {}

std::vector<AmpEntry> AmpLibrary::amps() const {
    std::vector<AmpEntry> result;
    std::error_code error;
    for (fs::directory_iterator file{root, error}, end; !error && file != end;
         file.increment(error)) {
        if (file->path().extension() != fileExtension) {
            continue;
        }
        const auto text = readTextFile(file->path());
        if (auto amp = text ? savedAmpFromJson(*text) : std::nullopt) {
            result.push_back({.amp = std::move(*amp), .file = file->path()});
        }
    }
    std::ranges::sort(result, {}, [](const AmpEntry& entry) {
        return std::tie(entry.amp.name, entry.file);
    });
    return result;
}

fs::path AmpLibrary::fileFor(std::string_view name) const {
    const auto fileName = safeFileName(name);
    return fileName.empty() ? fs::path{}
                            : root / pathFromUtf8(fileName + std::string{fileExtension});
}

std::string AmpLibrary::keyFor(std::string_view name) const {
    return toUtf8(fileFor(name).stem());
}

SaveResult AmpLibrary::save(const SavedAmp& amp, bool shouldReplace) const {
    const auto file = fileFor(amp.name);
    if (file.empty()) {
        return SaveResult::unusableName;
    }
    std::error_code error;
    if (!shouldReplace && fs::exists(file, error)) {
        return SaveResult::alreadyExists;
    }
    return writeTextFile(file, toJson(amp)) ? SaveResult::saved : SaveResult::failed;
}

SaveResult AmpLibrary::rename(const AmpEntry& entry, std::string_view newName) const {
    const auto file = fileFor(newName);
    if (file.empty()) {
        return SaveResult::unusableName;
    }
    // Names may differ in letters that file names can't have, or on Windows only in case.
    std::error_code error;
    const bool isSameFile = fs::equivalent(file, entry.file, error) && !error;
    if (!isSameFile && fs::exists(file, error)) {
        return SaveResult::alreadyExists;
    }
    auto amp = entry.amp;
    amp.name = newName;
    if (isSameFile) {
        return writeTextFile(entry.file, toJson(amp)) ? SaveResult::saved : SaveResult::failed;
    }
    // The old file goes last, so a crash in between leaves two amps and never none.
    if (!writeTextFile(file, toJson(amp))) {
        return SaveResult::failed;
    }
    return fs::remove(entry.file, error) ? SaveResult::saved : SaveResult::failed;
}

bool AmpLibrary::remove(const AmpEntry& entry) const {
    std::error_code error;
    return fs::remove(entry.file, error);
}

} // namespace valtor::model
