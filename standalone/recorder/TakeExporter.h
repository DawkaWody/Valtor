#pragma once

#include "plugin/ValtorProcessor.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <memory>
#include <optional>

namespace valtor::standalone {

/// Writes a take to a WAV or FLAC file, either as it was recorded or played through
/// another rig. It works on a thread of its own, as fast as the computer can.
class TakeExporter final : private juce::Thread {
public:
    struct Job {
        /// The finished sound of a take, or its dry guitar if there is a rig.
        juce::File source;
        /// The ending .flac chooses FLAC with 24 bits. Everything else becomes WAV with
        /// 32-bit float, which can't clip.
        juce::File destination;
        /// The state of a ValtorProcessor, or empty.
        juce::MemoryBlock rig;
        /// For modulators that follow it. The take starts with a beat.
        double beatsPerMinute = 120.0;
    };

    struct Result {
        enum class Status { done, cancelled, cannotRead, cannotWrite };

        Status status = Status::done;
        /// The highest level, as a gain. FLAC clips above 1.
        float peak = 0.0F;
        juce::File file;
    };

    TakeExporter();
    /// Cancels an export that still runs.
    ~TakeExporter() override;

    /// Interface thread. Does nothing while another export runs.
    void start(const Job& newJob);

    void cancel() { shouldCancel = true; }

    [[nodiscard]] bool isRunning() const { return running.load(); }

    /// From 0 to 1.
    [[nodiscard]] double progress() const { return currentProgress.load(); }

    /// Interface thread. The result of an export, once after its end.
    [[nodiscard]] std::optional<Result> takeResult();

    [[nodiscard]] static bool isFlac(const juce::File& file);

private:
    class Output;

    void run() override;
    [[nodiscard]] Result::Status exportSound(juce::AudioFormatReader& reader, Output& output);
    [[nodiscard]] bool copySound(juce::AudioFormatReader& reader, Output& output);
    [[nodiscard]] bool playThroughRig(juce::AudioFormatReader& reader, Output& output);

    Job job;
    /// Made and destroyed on the interface thread, as JUCE wants it.
    std::unique_ptr<plugin::ValtorProcessor> processor;
    std::atomic<bool> running{false};
    std::atomic<bool> shouldCancel{false};
    std::atomic<double> currentProgress{0.0};
    /// Written by the thread before running becomes false.
    std::optional<Result> result;
};

} // namespace valtor::standalone
