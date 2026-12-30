#pragma once

#include "standalone/practice/BackingTrack.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstdint>
#include <memory>

namespace valtor::standalone {

/// Why a backing track can't be played, or only its beginning.
enum class TrackProblem {
    none,
    missing,
    unreadable,
    tooLong,
    outOfMemory,
    /// The track plays up to the place where the file can't be read any more.
    cutOff,
};

/// Reads WAV, FLAC, OGG Vorbis and MP3 files into a BackingTrack, piece by piece.
class TrackDecoder {
public:
    TrackDecoder();

    /// The file patterns for a dialog that opens a track.
    [[nodiscard]] static juce::String filePattern();

    /// Opens another file. After a problem, there is nothing to decode.
    [[nodiscard]] TrackProblem open(const juce::File& file);

    [[nodiscard]] int sampleRate() const;

    /// Only an estimate for some MP3 files.
    [[nodiscard]] std::int64_t expectedLength() const;

    /// Adds the next piece to the track. Returns false when there is no more, and
    /// has then finished the track.
    [[nodiscard]] bool decodeNext(BackingTrack& track);

    /// What went wrong while decoding.
    [[nodiscard]] TrackProblem problem() const { return decodingProblem; }

private:
    [[nodiscard]] bool canReadMore() const;

    juce::AudioFormatManager formats;
    std::unique_ptr<juce::AudioFormatReader> reader;
    juce::AudioBuffer<float> buffer;
    std::int64_t position = 0;
    /// The length of an MP3 file is only known after reading all of it.
    bool isLengthReliable = true;
    bool isLastPieceSilent = false;
    TrackProblem decodingProblem = TrackProblem::none;
};

} // namespace valtor::standalone
