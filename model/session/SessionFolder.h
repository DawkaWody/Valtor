#pragma once

#include "model/session/Session.h"

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace valtor::model {

/// The files of one take.
struct TakeFiles {
    explicit TakeFiles(const std::filesystem::path& takeFolder)
        : folder(takeFolder)
        , dry(takeFolder / "dry.wav")
        , wet(takeFolder / "wet.wav")
        , rig(takeFolder / "rig.json")
        , unfinished(takeFolder / "unfinished.json") {}

    std::filesystem::path folder;
    /// The guitar as it came from the audio device, mono.
    std::filesystem::path dry;
    /// The finished sound of the rig, stereo. It starts at the same moment.
    std::filesystem::path wet;
    std::filesystem::path rig;
    /// Exists from the start of a recording until the session lists the take. If the
    /// app or computer stops in between, the take can be found by it.
    std::filesystem::path unfinished;
};

/// A session on disk: session.json and a folder for each take.
class SessionFolder {
public:
    explicit SessionFolder(std::filesystem::path sessionFolder);

    /// Makes a new folder, named after the session, and saves the session in it.
    /// Returns nothing if that fails.
    [[nodiscard]] static std::optional<SessionFolder>
    create(const std::filesystem::path& parent, const Session& session);

    [[nodiscard]] const std::filesystem::path& path() const { return folder; }

    /// Returns nothing if there is no session that this version can read.
    [[nodiscard]] std::optional<Session> load() const;

    [[nodiscard]] bool save(const Session& session) const;

    [[nodiscard]] TakeFiles filesOf(const Take& take) const;

    /// Makes the folder of a new take, with its rig and the mark of an unfinished
    /// recording. The name is followed by the number of the take. Returns nothing if
    /// that fails.
    [[nodiscard]] std::optional<Take>
    beginTake(std::string_view name, std::string_view recordedAt, std::string_view rigJson) const;

    /// Adds a recorded take to the session and saves it. If that fails, the session
    /// stays as it is, and the take is still marked as unfinished.
    [[nodiscard]] bool finishTake(Session& session, const Take& take) const;

    /// Recordings that never became part of the session.
    [[nodiscard]] std::vector<Take> unfinishedTakes(const Session& session) const;

private:
    std::filesystem::path folder;
};

/// The folders in this one that contain a session, by name. They may be unreadable.
[[nodiscard]] std::vector<SessionFolder> findSessions(const std::filesystem::path& parent);

} // namespace valtor::model
