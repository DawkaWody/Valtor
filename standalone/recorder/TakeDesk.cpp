#include "standalone/recorder/TakeDesk.h"

#include "engine/dsp/Decibels.h"
#include "model/library/TextFile.h"

#include <algorithm>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr double usualSampleRate = 48000.0;

juce::String notSaved() {
    return TRANS("The session couldn't be saved. Is the disk full or read-only?");
}

juce::String textFor(TakeRecorder::EndReason reason) {
    switch (reason) {
    case TakeRecorder::EndReason::audioStopped:
        return TRANS("The sound was turned off or the audio device changed.");
    case TakeRecorder::EndReason::diskFull:
        return TRANS("The disk is almost full.");
    case TakeRecorder::EndReason::diskTooSlow:
        return TRANS("The disk was too slow.");
    case TakeRecorder::EndReason::writingFailed:
        return TRANS("The disk couldn't be written.");
    case TakeRecorder::EndReason::stopped:
        break;
    }
    return {};
}

} // namespace

TakeDesk::TakeDesk(
    plugin::ValtorProcessor& liveProcessor,
    SessionShelf& sessionShelf,
    Metronome& metronomeToUse,
    TakeRecorder::Options recorderOptions
)
    : processor(liveProcessor)
    , shelf(sessionShelf)
    , metronome(metronomeToUse)
    , options(std::move(recorderOptions))
    , takeRecorder(metronomeToUse, options) {
    if (shelf.numUnreadable() > 0) {
        tell(
            TRANS(
                "Sessions that couldn't be read, because they are damaged or from a newer "
                "version:"
            ) + " " +
                juce::String(shelf.numUnreadable()),
            true
        );
    }
}

TakeDesk::~TakeDesk() {
    if (isRecording()) {
        update(); // A recording that has just begun still needs its files.
        takeRecorder.finishWithoutAudio();
        update();
    }
}

void TakeDesk::tell(const juce::String& text, bool isWarning, Question question) {
    latest = {.text = text, .isWarning = isWarning, .question = question};
    hasNews = true;
}

TakeDesk::Notice TakeDesk::notice() const {
    const auto& unfinished = shelf.unfinishedTakes();
    if (latest.text.isNotEmpty() || unfinished.empty() || isRecording()) {
        return latest;
    }
    const auto& first = unfinished.front();
    const auto length = juce::RelativeTime::seconds(first.take.lengthSeconds).getDescription();
    return {
        .text = TRANS("Valtor stopped during a recording. Keep the take?") + " (" +
                juce::String::fromUTF8(first.sessionName.c_str()) + ", " + length + ")",
        .isWarning = true,
        .question = Question::keepUnfinishedTake,
    };
}

bool TakeDesk::update() {
    takeRecorder.setRigLatency(processor.getLatencySamples());
    if (takeRecorder.needsFiles()) {
        beginTake();
    }
    if (const auto result = takeRecorder.takeResult()) {
        finishRecording(*result);
    }
    if (const auto result = exporter.takeResult()) {
        finishExport(*result);
    }
    if (takePlayer.takeFailure()) {
        tell(TRANS("The sound of this take is missing or damaged."), true);
    }
    return std::exchange(hasNews, false);
}

void TakeDesk::answer(bool isYes) {
    const auto question = notice().question;
    tell({});
    switch (question) {
    case Question::keepUnfinishedTake:
        if (isYes) {
            keepUnfinishedTake();
        } else {
            finishRemoval(shelf.removeUnfinishedTake(false), Question::deleteUnfinishedTakeForGood);
        }
        break;
    case Question::deleteTakeForGood:
        if (isYes) {
            finishRemoval(shelf.removeTake(takeToDelete, true), Question::none);
        }
        break;
    case Question::deleteUnfinishedTakeForGood:
        if (isYes) {
            finishRemoval(shelf.removeUnfinishedTake(true), Question::none);
        }
        break;
    case Question::bringBackRig:
        if (isYes) {
            bringBackRig();
        }
        break;
    case Question::none:
        break;
    }
}

void TakeDesk::keepUnfinishedTake() {
    takePlayer.stop();
    if (shelf.keepUnfinishedTake()) {
        tell(TRANS("The take was kept."));
    } else {
        tell(notSaved(), true);
    }
}

void TakeDesk::toggleRecording() {
    if (isRecording()) {
        takeRecorder.stop();
        return;
    }
    takePlayer.stop();
    if (!takeRecorder.isHearing()) {
        tell(TRANS("Turn the sound on first, at the top left."), true);
        return;
    }
    takeRecorder.start(processor.getLatencySamples());
    isBusy = true;
    tell({});
}

void TakeDesk::beginTake() {
    juce::MemoryBlock rig;
    processor.getStateInformation(rig);
    const auto take = shelf.beginTake(rig.toString().toStdString());
    if (!take) {
        takeRecorder.provideFiles(std::nullopt);
        return;
    }
    recordedTake = take;
    const auto files = shelf.filesOf(*take);
    takeRecorder.provideFiles(
        RecordingFiles{
            .dry = toFile(files.dry),
            .wet = toFile(files.wet),
            .others = {toFile(files.rig), toFile(files.unfinished)},
        }
    );
    tell(TRANS("Recording. The take keeps the rig as it was at the start."));
}

void TakeDesk::finishRecording(const TakeRecorder::Result& result) {
    isBusy = false;
    const auto reason = textFor(result.reason);
    if (!recordedTake) {
        if (result.reason == TakeRecorder::EndReason::stopped) {
            tell(TRANS("The recording was cancelled."));
        } else {
            tell(TRANS("Nothing was recorded.") + " " + reason, true);
        }
        return;
    }
    auto take = *recordedTake;
    recordedTake.reset();
    const bool isWarning = result.reason != TakeRecorder::EndReason::stopped;
    if (result.seconds <= 0.0) {
        shelf.abandonTake(take);
        tell(TRANS("Nothing was recorded.") + " " + reason, true);
        return;
    }
    take.lengthSeconds = result.seconds;
    if (!shelf.finishTake(take)) {
        tell(
            reason + " " +
                TRANS(
                    "The session couldn't be saved. Valtor offers the take again at its next "
                    "start."
                ),
            true
        );
        return;
    }
    tell(
        isWarning ? reason + " " + TRANS("What was recorded so far was kept.")
                  : TRANS("The take was saved."),
        isWarning
    );
}

void TakeDesk::togglePlaying(const model::Take& take, TakePlayer::Mode mode) {
    if (isRecording()) {
        return;
    }
    if (playingTake() == take.folder && playedMode == mode) {
        takePlayer.stop();
        return;
    }
    if (!takeRecorder.isHearing()) {
        tell(TRANS("Turn the sound on first, at the top left."), true);
        return;
    }
    tell({});
    const auto files = shelf.filesOf(take);
    playedTake = take.folder;
    playedMode = mode;
    takePlayer.play(toFile(mode == TakePlayer::Mode::throughRig ? files.dry : files.wet), mode);
}

std::string TakeDesk::playingTake() const {
    return takePlayer.isPlaying() ? playedTake : std::string{};
}

void TakeDesk::loadRig(const model::Take& take) {
    const auto json = model::readTextFile(shelf.filesOf(take).rig);
    if (!json || !model::rigStateFromJson(*json)) {
        tell(TRANS("The rig of this take is missing or damaged."), true);
        return;
    }
    processor.getStateInformation(previousRig);
    processor.setStateInformation(json->data(), static_cast<int>(json->size()));
    const auto units = processor.rigController().units();
    const bool isFileMissing = std::ranges::any_of(units, &model::UnitInfo::isFileMissing);
    tell(
        isFileMissing ? TRANS("The rig was loaded, but a capture or impulse response is missing.")
                      : TRANS("The rig of the take was loaded."),
        isFileMissing,
        Question::bringBackRig
    );
}

void TakeDesk::bringBackRig() {
    processor.setStateInformation(previousRig.getData(), static_cast<int>(previousRig.getSize()));
    tell(TRANS("Your rig is back."));
}

void TakeDesk::exportTake(
    const model::Take& take, const juce::File& destination, bool withCurrentRig
) {
    if (exporter.isRunning() || isRecording()) {
        return;
    }
    const auto files = shelf.filesOf(take);
    if (destination.isAChildOf(toFile(files.folder))) {
        tell(TRANS("Please choose a folder outside the take."), true);
        return;
    }
    TakeExporter::Job job{
        .source = toFile(withCurrentRig ? files.dry : files.wet),
        .destination = destination,
        .rig = {},
        .beatsPerMinute = metronome.tempo(),
    };
    if (withCurrentRig) {
        processor.getStateInformation(job.rig);
    }
    exporter.start(job);
    tell(TRANS("Exporting..."));
}

std::optional<double> TakeDesk::exportProgress() const {
    return exporter.isRunning() ? std::optional{exporter.progress()} : std::nullopt;
}

void TakeDesk::finishExport(const TakeExporter::Result& result) {
    using Status = TakeExporter::Result::Status;
    switch (result.status) {
    case Status::cancelled:
        tell(TRANS("The export was cancelled."));
        return;
    case Status::cannotRead:
        tell(TRANS("The sound of this take is missing or damaged."), true);
        return;
    case Status::cannotWrite:
        tell(TRANS("The export couldn't be written. Is the disk full or read-only?"), true);
        return;
    case Status::done:
        break;
    }
    if (result.peak > 1.0F && TakeExporter::isFlac(result.file)) {
        const auto excess = juce::String(engine::gainToDecibels(result.peak), 1);
        tell(
            TRANS("Exported, but FLAC cuts off peaks. Use WAV, or turn the output level down by") +
                " " + excess + " dB.",
            true
        );
        return;
    }
    tell(TRANS("Exported:") + " " + result.file.getFileName());
}

void TakeDesk::removeTake(const model::Take& take) {
    if (isRecording()) {
        return;
    }
    if (exporter.isRunning()) {
        tell(TRANS("Please wait until the export has ended."), true);
        return;
    }
    if (playingTake() == take.folder) {
        takePlayer.stopAndClose(); // Windows can't delete open files.
    }
    takeToDelete = take;
    finishRemoval(shelf.removeTake(takeToDelete, false), Question::deleteTakeForGood);
}

void TakeDesk::finishRemoval(SessionShelf::Removal removal, Question ifTrashFailed) {
    switch (removal) {
    case SessionShelf::Removal::done:
        tell(TRANS("The take was deleted."));
        break;
    case SessionShelf::Removal::saveFailed:
        tell(notSaved(), true);
        break;
    case SessionShelf::Removal::trashFailed:
        if (ifTrashFailed == Question::none) {
            tell(TRANS("The take couldn't be deleted."), true);
        } else {
            tell(TRANS("There is no trash here. Delete the take for good?"), true, ifTrashFailed);
        }
        break;
    }
}

void TakeDesk::edit(const std::function<void(model::Session&)>& change) {
    const bool wasInList = shelf.openIndex() >= 0;
    if (!shelf.edit(change)) {
        tell(notSaved(), true);
    } else if (!wasInList) {
        hasNews = true; // The first change puts a new session in the list.
    }
}

double TakeDesk::secondsLeftOnDisk() const {
    const double rate = takeRecorder.sampleRate();
    const double bytesPerSecond =
        TakeWriter::bytesPerSample * (rate > 0.0 ? rate : usualSampleRate);
    // The folder may not exist yet, but one above it does.
    auto folder = shelf.root();
    while (!folder.isDirectory() && folder.getParentDirectory() != folder) {
        folder = folder.getParentDirectory();
    }
    const auto bytes = options.freeSpace(folder) - TakeWriter::reservedBytes;
    return static_cast<double>(std::max<juce::int64>(bytes, 0)) / bytesPerSecond;
}

} // namespace valtor::standalone
