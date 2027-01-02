#pragma once

#include "model/session/SessionFolder.h"
#include "standalone/practice/Metronome.h"

#include <juce_data_structures/juce_data_structures.h>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace valtor::standalone {

/// The sessions in the user's folder and the one that is open. Only for the interface
/// thread.
///
/// Every change is saved at once. A new session gets its folder with the first change or
/// take, so that looking around leaves nothing behind.
///
/// The tempo of the open session is that of the metronome. Opening a session sets the
/// metronome, and a new one takes over its tempo. A changed tempo is saved with the next
/// change or take, or when the session is left.
class SessionShelf {
public:
    using MoveToTrash = std::function<bool(const juce::File&)>;

    /// A take that was being recorded when the app or the computer stopped.
    struct UnfinishedTake {
        model::SessionFolder folder;
        std::string sessionName;
        model::Take take;
    };

    enum class Removal { done, trashFailed, saveFailed };

    /// Opens the last session again. The trash can be replaced for tests.
    SessionShelf(
        juce::PropertiesFile& settingsFile,
        const juce::File& defaultFolder,
        Metronome& metronomeToUse,
        MoveToTrash trash = [](const juce::File& file) { return file.moveToTrash(); }
    );

    ~SessionShelf() { saveTempo(); }

    /// For something else that belongs to the open session.
    struct Companion {
        /// The session is about to be left, and can still be changed.
        std::function<void()> beforeLeaving;
        /// Another session is open now, perhaps a new one.
        std::function<void()> afterOpening;
    };

    /// An empty one ends the connection.
    void setCompanion(Companion newCompanion) { companion = std::move(newCompanion); }

    SessionShelf(const SessionShelf&) = delete;
    SessionShelf& operator=(const SessionShelf&) = delete;
    SessionShelf(SessionShelf&&) = delete;
    SessionShelf& operator=(SessionShelf&&) = delete;

    /// Where sessions are kept.
    [[nodiscard]] juce::File root() const;

    /// Keeps sessions here from now on. Nothing is moved.
    void setRoot(const juce::File& folder);

    [[nodiscard]] juce::StringArray sessionNames() const;

    /// The place of the open session in the list, or -1 if it isn't saved yet.
    [[nodiscard]] int openIndex() const;

    /// How many session files are damaged or come from a newer version.
    [[nodiscard]] int numUnreadable() const { return unreadable; }

    /// Returns false and keeps the open one if the session can't be read any more.
    bool open(int index);
    void startNew();

    /// The folder of the open session, or none if it isn't saved yet.
    [[nodiscard]] juce::File openFolder() const;

    /// Its tempo may be older than that of the metronome.
    [[nodiscard]] const model::Session& session() const { return current; }

    /// Changes the open session and saves it. If that fails, nothing changes.
    [[nodiscard]] bool edit(const std::function<void(model::Session&)>& change);

    /// Makes the files of a new take. Returns nothing if that fails.
    [[nodiscard]] std::optional<model::Take> beginTake(const std::string& rigJson);
    [[nodiscard]] bool finishTake(const model::Take& take);
    /// Removes the files of a take without a sound.
    void abandonTake(const model::Take& take);

    /// Deletes a listed take. Moves its files to the system's trash if possible.
    [[nodiscard]] Removal removeTake(const model::Take& take, bool shouldDeleteForGood);

    [[nodiscard]] model::TakeFiles filesOf(const model::Take& take) const;

    [[nodiscard]] const std::vector<UnfinishedTake>& unfinishedTakes() const { return unfinished; }

    /// Adds the first unfinished take to its session and opens that.
    [[nodiscard]] bool keepUnfinishedTake();
    [[nodiscard]] Removal removeUnfinishedTake(bool shouldDeleteForGood);

private:
    struct Entry {
        model::SessionFolder folder;
        std::string name;
    };

    void scan();
    void saveTempo();
    /// Saves what belongs to the open session but isn't saved at once.
    void prepareToLeave();
    void show(const model::SessionFolder& folder, model::Session session);
    /// The folder of the open session, made if necessary. Nothing if that fails.
    [[nodiscard]] const model::SessionFolder* savedFolder();
    [[nodiscard]] bool removeFiles(const juce::File& folder, bool shouldDeleteForGood) const;

    juce::PropertiesFile& settings;
    juce::File defaultRoot;
    Metronome& metronome;
    MoveToTrash moveToTrash;
    Companion companion;
    std::vector<Entry> entries;
    std::vector<UnfinishedTake> unfinished;
    int unreadable = 0;
    model::Session current;
    /// Nothing until the session is saved for the first time.
    std::optional<model::SessionFolder> currentFolder;
};

[[nodiscard]] juce::File toFile(const std::filesystem::path& path);

} // namespace valtor::standalone
