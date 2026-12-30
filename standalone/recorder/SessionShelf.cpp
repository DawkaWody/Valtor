#include "standalone/recorder/SessionShelf.h"

#include "model/library/Utf8Path.h"
#include "standalone/recorder/TakeReader.h"

#include <algorithm>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr auto rootKey = "sessionsFolder";
constexpr auto lastSessionKey = "lastSession";

std::filesystem::path toPath(const juce::File& file) {
    return model::pathFromUtf8(file.getFullPathName().toStdString());
}

double lengthOf(const juce::File& file) {
    const auto reader = openSoundFile(file);
    return reader == nullptr ? 0.0
                             : static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
}

} // namespace

juce::File toFile(const std::filesystem::path& path) {
    return juce::File{juce::String::fromUTF8(model::toUtf8(path).c_str())};
}

SessionShelf::SessionShelf(
    juce::PropertiesFile& settingsFile,
    const juce::File& defaultFolder,
    Metronome& metronomeToUse,
    MoveToTrash trash
)
    : settings(settingsFile)
    , defaultRoot(defaultFolder)
    , metronome(metronomeToUse)
    , moveToTrash(std::move(trash)) {
    scan();
    startNew();
    const auto last = settings.getValue(lastSessionKey);
    for (const auto& entry : entries) {
        if (toFile(entry.folder.path()).getFullPathName() == last) {
            if (auto session = entry.folder.load()) {
                show(entry.folder, std::move(*session));
            }
            return;
        }
    }
}

juce::File SessionShelf::root() const {
    const auto chosen = settings.getValue(rootKey);
    return juce::File::isAbsolutePath(chosen) ? juce::File{chosen} : defaultRoot;
}

void SessionShelf::saveTempo() {
    const double tempo = metronome.tempo();
    if (currentFolder && !juce::approximatelyEqual(current.tempo, tempo)) {
        current.tempo = tempo;
        // The tempo alone is not worth a message when the disk is full.
        static_cast<void>(currentFolder->save(current));
    }
}

void SessionShelf::prepareToLeave() {
    if (companion.beforeLeaving) {
        companion.beforeLeaving();
    }
    saveTempo();
}

void SessionShelf::setRoot(const juce::File& folder) {
    prepareToLeave();
    settings.setValue(rootKey, folder.getFullPathName());
    scan();
    startNew();
    if (!entries.empty()) {
        open(0);
    }
}

void SessionShelf::scan() {
    entries.clear();
    unfinished.clear();
    unreadable = 0;
    for (const auto& folder : model::findSessions(toPath(root()))) {
        const auto session = folder.load();
        if (!session) {
            ++unreadable;
            continue;
        }
        entries.push_back({.folder = folder, .name = session->name});
        for (auto& take : folder.unfinishedTakes(*session)) {
            take.lengthSeconds = lengthOf(toFile(folder.filesOf(take).dry));
            if (take.lengthSeconds > 0.0) {
                unfinished.push_back(
                    {.folder = folder, .sessionName = session->name, .take = std::move(take)}
                );
            }
        }
    }
}

juce::StringArray SessionShelf::sessionNames() const {
    juce::StringArray names;
    for (const auto& entry : entries) {
        const auto name = juce::String::fromUTF8(entry.name.c_str());
        names.add(name.isEmpty() ? toFile(entry.folder.path()).getFileName() : name);
    }
    return names;
}

int SessionShelf::openIndex() const {
    if (!currentFolder) {
        return -1;
    }
    const auto entry = std::ranges::find_if(entries, [this](const Entry& candidate) {
        return candidate.folder.path() == currentFolder->path();
    });
    return entry == entries.end() ? -1 : static_cast<int>(entry - entries.begin());
}

bool SessionShelf::open(int index) {
    if (index < 0 || std::cmp_greater_equal(index, entries.size())) {
        return false;
    }
    prepareToLeave();
    const auto folder = entries[static_cast<std::size_t>(index)].folder;
    auto session = folder.load();
    if (!session) {
        return false;
    }
    show(folder, std::move(*session));
    return true;
}

void SessionShelf::show(const model::SessionFolder& folder, model::Session session) {
    current = std::move(session);
    metronome.setTempo(current.tempo);
    currentFolder = folder;
    settings.setValue(lastSessionKey, toFile(folder.path()).getFullPathName());
    if (companion.afterOpening) {
        companion.afterOpening();
    }
}

juce::File SessionShelf::openFolder() const {
    return currentFolder ? toFile(currentFolder->path()) : juce::File{};
}

void SessionShelf::startNew() {
    prepareToLeave();
    const auto names = sessionNames();
    const auto today = TRANS("Session") + " " + juce::Time::getCurrentTime().formatted("%Y-%m-%d");
    auto name = today;
    for (int number = 2; names.contains(name); ++number) {
        name = today + " (" + juce::String(number) + ")";
    }
    current = model::Session{.name = name.toStdString(), .tempo = metronome.tempo()};
    currentFolder.reset();
    if (companion.afterOpening) {
        companion.afterOpening();
    }
}

const model::SessionFolder* SessionShelf::savedFolder() {
    if (!currentFolder) {
        currentFolder = model::SessionFolder::create(toPath(root()), current);
        if (currentFolder) {
            entries.push_back({.folder = *currentFolder, .name = current.name});
            settings.setValue(lastSessionKey, toFile(currentFolder->path()).getFullPathName());
        }
    }
    return currentFolder ? &*currentFolder : nullptr;
}

bool SessionShelf::edit(const std::function<void(model::Session&)>& change) {
    auto changed = current;
    change(changed);
    if (changed == current) {
        return true;
    }
    changed.tempo = metronome.tempo();
    const auto* folder = savedFolder();
    if (folder == nullptr || !folder->save(changed)) {
        return false;
    }
    current = std::move(changed);
    const int index = openIndex();
    if (index >= 0) {
        entries[static_cast<std::size_t>(index)].name = current.name;
    }
    return true;
}

std::optional<model::Take> SessionShelf::beginTake(const std::string& rigJson) {
    const auto* folder = savedFolder();
    if (folder == nullptr) {
        return std::nullopt;
    }
    saveTempo();
    return folder->beginTake(
        TRANS("Take").toStdString(),
        juce::Time::getCurrentTime().toISO8601(true).toStdString(),
        rigJson
    );
}

bool SessionShelf::finishTake(const model::Take& take) {
    current.tempo = metronome.tempo();
    return currentFolder && currentFolder->finishTake(current, take);
}

void SessionShelf::abandonTake(const model::Take& take) {
    if (currentFolder) {
        toFile(currentFolder->filesOf(take).folder).deleteRecursively();
    }
}

bool SessionShelf::removeFiles(const juce::File& folder, bool shouldDeleteForGood) const {
    if (!folder.exists()) {
        return true;
    }
    return shouldDeleteForGood ? folder.deleteRecursively() : moveToTrash(folder);
}

SessionShelf::Removal SessionShelf::removeTake(const model::Take& take, bool shouldDeleteForGood) {
    if (!removeFiles(toFile(filesOf(take).folder), shouldDeleteForGood)) {
        return Removal::trashFailed;
    }
    const auto folder = take.folder; // The take may be one of those that move.
    const bool isSaved = edit([&folder](model::Session& session) {
        std::erase_if(session.takes, [&folder](const model::Take& candidate) {
            return candidate.folder == folder;
        });
    });
    return isSaved ? Removal::done : Removal::saveFailed;
}

model::TakeFiles SessionShelf::filesOf(const model::Take& take) const {
    return currentFolder ? currentFolder->filesOf(take) : model::TakeFiles{{}};
}

bool SessionShelf::keepUnfinishedTake() {
    if (unfinished.empty()) {
        return false;
    }
    prepareToLeave();
    const auto kept = unfinished.front();
    auto session = kept.folder.load();
    if (!session || !kept.folder.finishTake(*session, kept.take)) {
        return false;
    }
    unfinished.erase(unfinished.begin());
    show(kept.folder, std::move(*session));
    return true;
}

SessionShelf::Removal SessionShelf::removeUnfinishedTake(bool shouldDeleteForGood) {
    if (unfinished.empty()) {
        return Removal::done;
    }
    const auto& first = unfinished.front();
    if (!removeFiles(toFile(first.folder.filesOf(first.take).folder), shouldDeleteForGood)) {
        return Removal::trashFailed;
    }
    unfinished.erase(unfinished.begin());
    return Removal::done;
}

} // namespace valtor::standalone
