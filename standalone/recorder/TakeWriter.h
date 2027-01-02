#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <functional>
#include <memory>
#include <vector>

namespace valtor::standalone {

/// Where a recording goes.
struct RecordingFiles {
    juce::File dry;
    juce::File wet;
    /// Files that must be safely on the disk before the recording starts.
    std::vector<juce::File> others;
};

/// Writes the two sound files of a take. Both are complete and readable on the disk
/// after every second, so a crash or power cut costs no more than that.
class TakeWriter {
public:
    static constexpr int numWetChannels = 2;
    /// What a sample of a take needs on the disk, with 32-bit samples.
    static constexpr double bytesPerSample = 4.0 * (1 + numWetChannels);
    /// Recording ends before the disk is quite full, so that the session can be saved.
    static constexpr juce::int64 reservedBytes = juce::int64{100} * 1024 * 1024;

    enum class Status { good, diskFull, failed };

    /// Returns the free space on the disk of a file.
    using FreeSpace = std::function<juce::int64(const juce::File&)>;

    TakeWriter(const RecordingFiles& files, double sampleRate, FreeSpace freeSpace);

    /// Adds samples of the guitar and of both channels of the finished sound.
    void write(const float* dry, const float* const* wet, int numSamples);

    /// Whether everything has worked so far. After a problem, nothing more is written.
    [[nodiscard]] Status status() const { return currentStatus; }

    [[nodiscard]] juce::int64 numSamples() const { return samplesWritten; }

    /// Makes everything written so far safe.
    void secure();

private:
    struct SoundFile {
        SoundFile(const juce::File& file, double sampleRate, int numChannels);
        [[nodiscard]] bool write(const float* const* channels, int numSamples) const;
        [[nodiscard]] bool secure() const;

        /// Owned by the writer.
        juce::FileOutputStream* stream = nullptr;
        std::unique_ptr<juce::AudioFormatWriter> writer;
    };

    juce::File location;
    FreeSpace freeSpaceOf;
    juce::int64 samplesPerSecond;
    SoundFile dryFile;
    SoundFile wetFile;
    juce::int64 samplesWritten = 0;
    juce::int64 samplesSecured = 0;
    Status currentStatus = Status::good;
};

} // namespace valtor::standalone
