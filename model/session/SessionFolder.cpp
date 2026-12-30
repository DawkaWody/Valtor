#include "model/session/SessionFolder.h"

#include "model/library/TextFile.h"
#include "model/library/Utf8Path.h"

#include <algorithm>
#include <string>
#include <system_error>
#include <utility>

namespace valtor::model {

namespace {

constexpr auto sessionFileName = "session.json";
constexpr auto takeFolderPrefix = "take-";
constexpr int maximumAttempts = 100000;

/// Every folder directly inside this one, by name.
std::vector<std::filesystem::path> foldersIn(const std::filesystem::path& parent) {
    std::vector<std::filesystem::path> folders;
    std::error_code error;
    std::filesystem::directory_iterator entry{parent, error};
    while (!error && entry != std::filesystem::directory_iterator{}) {
        std::error_code ignored;
        if (entry->is_directory(ignored)) {
            folders.push_back(entry->path());
        }
        entry.increment(error);
    }
    std::ranges::sort(folders);
    return folders;
}

} // namespace

SessionFolder::SessionFolder(std::filesystem::path sessionFolder)
    : folder(std::move(sessionFolder)) {}

std::optional<SessionFolder>
SessionFolder::create(const std::filesystem::path& parent, const Session& session) {
    std::error_code error;
    std::filesystem::create_directories(parent, error);
    auto name = safeFileName(session.name);
    if (name.empty()) {
        name = "Session";
    }
    // create_directory() returns false without an error if the folder exists.
    for (int number = 1; !error && number < maximumAttempts; ++number) {
        const auto suffix = number == 1 ? std::string{} : " " + std::to_string(number);
        SessionFolder result{parent / pathFromUtf8(name + suffix)};
        if (std::filesystem::create_directory(result.folder, error)) {
            return result.save(session) ? std::optional{std::move(result)} : std::nullopt;
        }
    }
    return std::nullopt;
}

std::optional<Session> SessionFolder::load() const {
    const auto text = readTextFile(folder / sessionFileName);
    return text ? sessionFromJson(*text) : std::nullopt;
}

bool SessionFolder::save(const Session& session) const {
    return writeTextFile(folder / sessionFileName, toJson(session));
}

TakeFiles SessionFolder::filesOf(const Take& take) const {
    return TakeFiles{folder / pathFromUtf8(take.folder)};
}

std::optional<Take> SessionFolder::beginTake(
    std::string_view name, std::string_view recordedAt, std::string_view rigJson
) const {
    std::error_code error;
    for (int number = 1; !error && number < maximumAttempts; ++number) {
        const Take take{
            .folder = takeFolderPrefix + std::to_string(number),
            .name = std::string{name} + " " + std::to_string(number),
            .recordedAt = std::string{recordedAt},
        };
        const auto files = filesOf(take);
        if (std::filesystem::create_directory(files.folder, error)) {
            const bool isReady =
                writeTextFile(files.rig, rigJson) && writeTextFile(files.unfinished, toJson(take));
            return isReady ? std::optional{take} : std::nullopt;
        }
    }
    return std::nullopt;
}

bool SessionFolder::finishTake(Session& session, const Take& take) const {
    auto changed = session;
    changed.takes.push_back(take);
    if (!save(changed)) {
        return false;
    }
    session = std::move(changed);
    std::error_code ignored; // A listed take is never offered again, even with its mark.
    std::filesystem::remove(filesOf(take).unfinished, ignored);
    return true;
}

std::vector<Take> SessionFolder::unfinishedTakes(const Session& session) const {
    std::vector<Take> takes;
    for (const auto& takeFolder : foldersIn(folder)) {
        const auto name = toUtf8(takeFolder.filename());
        const TakeFiles files{takeFolder};
        std::error_code error;
        const bool isListed =
            std::ranges::find(session.takes, name, &Take::folder) != session.takes.end();
        if (isListed || safeFileName(name) != name ||
            !std::filesystem::is_regular_file(files.unfinished, error)) {
            continue;
        }
        // The mark counts even if a power cut has emptied it.
        const auto text = readTextFile(files.unfinished);
        auto take = (text ? takeFromJson(*text) : std::nullopt).value_or(Take{.name = name});
        take.folder = name;
        takes.push_back(std::move(take));
    }
    return takes;
}

std::vector<SessionFolder> findSessions(const std::filesystem::path& parent) {
    std::vector<SessionFolder> sessions;
    for (const auto& folder : foldersIn(parent)) {
        std::error_code error;
        if (std::filesystem::is_regular_file(folder / sessionFileName, error)) {
            sessions.emplace_back(folder);
        }
    }
    return sessions;
}

} // namespace valtor::model
