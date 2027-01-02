#pragma once

#include "plugin/ValtorProcessor.h"
#include "standalone/recorder/SessionShelf.h"
#include "standalone/recorder/TakeExporter.h"
#include "standalone/recorder/TakePlayer.h"
#include "standalone/recorder/TakeRecorder.h"

#include <optional>

namespace valtor::standalone {

/// Everything the user can do with recordings, without the interface: it connects the
/// sessions with the recorder, the player, the exporter and the rig that plays. Only for
/// the interface thread.
class TakeDesk {
public:
    /// What the user has to decide next to a notice.
    enum class Question {
        none,
        keepUnfinishedTake,
        deleteTakeForGood,
        deleteUnfinishedTakeForGood,
        bringBackRig,
    };

    /// The latest thing to tell the user. The text is translated.
    struct Notice {
        juce::String text;
        bool isWarning = false;
        Question question = Question::none;
    };

    /// All must outlive this object.
    TakeDesk(
        plugin::ValtorProcessor& liveProcessor,
        SessionShelf& sessionShelf,
        Metronome& metronomeToUse,
        TakeRecorder::Options recorderOptions = {}
    );
    /// Keeps a take that is still being recorded. The audio device must be closed.
    ~TakeDesk();
    TakeDesk(const TakeDesk&) = delete;
    TakeDesk& operator=(const TakeDesk&) = delete;
    TakeDesk(TakeDesk&&) = delete;
    TakeDesk& operator=(TakeDesk&&) = delete;

    /// Sessions must not be opened or left while recording. See isRecording().
    [[nodiscard]] SessionShelf& sessions() { return shelf; }

    [[nodiscard]] TakeRecorder& recorder() { return takeRecorder; }

    [[nodiscard]] TakePlayer& player() { return takePlayer; }

    /// Call this regularly. It finishes recordings and exports that have ended. Returns
    /// true if the sessions, the takes or the notice have changed.
    bool update();

    [[nodiscard]] Notice notice() const;
    void answer(bool isYes);

    /// Also true while the recorder waits for the count-in or the first note.
    [[nodiscard]] bool isRecording() const { return isBusy; }

    /// Starts a take in the open session, ends it, or cancels it while it waits.
    void toggleRecording();

    /// Plays a take, or stops if it plays already in this way.
    void togglePlaying(const model::Take& take, TakePlayer::Mode mode);

    /// The folder of the take that plays, or empty.
    [[nodiscard]] std::string playingTake() const;

    [[nodiscard]] TakePlayer::Mode playingMode() const { return playedMode; }

    /// Gives the live rig the sound that the take was recorded with.
    void loadRig(const model::Take& take);

    /// Without the current rig, the take is exported as it was recorded.
    void exportTake(const model::Take& take, const juce::File& destination, bool withCurrentRig);

    void cancelExport() { exporter.cancel(); }

    /// From 0 to 1, or nothing if no export runs.
    [[nodiscard]] std::optional<double> exportProgress() const;

    void removeTake(const model::Take& take);

    /// Changes the open session, and tells the user if that can't be saved.
    void edit(const std::function<void(model::Session&)>& change);

    /// How long a recording could go on until the disk is full.
    [[nodiscard]] double secondsLeftOnDisk() const;

private:
    void tell(const juce::String& text, bool isWarning = false, Question question = Question::none);
    void beginTake();
    void finishRecording(const TakeRecorder::Result& result);
    void finishExport(const TakeExporter::Result& result);
    void finishRemoval(SessionShelf::Removal removal, Question ifTrashFailed);
    void keepUnfinishedTake();
    void bringBackRig();

    plugin::ValtorProcessor& processor;
    SessionShelf& shelf;
    const Metronome& metronome;
    TakeRecorder::Options options;
    TakeRecorder takeRecorder;
    TakePlayer takePlayer;
    TakeExporter exporter;
    Notice latest;
    bool hasNews = false;
    bool isBusy = false;
    /// Nothing until the recording has begun, so that waiting leaves no files.
    std::optional<model::Take> recordedTake;
    std::string playedTake;
    TakePlayer::Mode playedMode = TakePlayer::Mode::throughRig;
    /// The take that waits for the answer to deleteTakeForGood.
    model::Take takeToDelete;
    /// The rig from before loadRig().
    juce::MemoryBlock previousRig;
};

} // namespace valtor::standalone
