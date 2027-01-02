#include "standalone/practice/TrackDecoder.h"

#include <algorithm>
#include <new>
#include <span>

namespace valtor::standalone {

namespace {

constexpr int pieceLength = 4096;

/// One MP3 frame. A larger piece would be lost whole if its last frame is damaged.
constexpr int mp3PieceLength = 1152;

constexpr double lowestSampleRate = 8000.0;
constexpr double highestSampleRate = 384000.0;

/// A track counts as cut off if less than this share of it can be read.
/// Estimated lengths are never exact.
constexpr double completeShare = 0.95;

} // namespace

TrackDecoder::TrackDecoder() {
    // JUCE's own list depends on the system, so it isn't used.
    formats.registerFormat(new juce::WavAudioFormat, true);
    formats.registerFormat(new juce::FlacAudioFormat, false);
    formats.registerFormat(new juce::OggVorbisAudioFormat, false);
    formats.registerFormat(new juce::MP3AudioFormat, false);
}

juce::String TrackDecoder::filePattern() {
    return "*.wav;*.flac;*.ogg;*.mp3";
}

TrackProblem TrackDecoder::open(const juce::File& file) {
    decodingProblem = TrackProblem::none;
    position = 0;
    isLastPieceSilent = false;
    reader.reset();
    if (!file.existsAsFile()) {
        return TrackProblem::missing;
    }
    // Chooses by the file's ending. The MP3 decoder would accept many other files.
    reader.reset(formats.createReaderFor(file));
    if (reader == nullptr) {
        return TrackProblem::unreadable;
    }
    const bool isUsable = reader->sampleRate >= lowestSampleRate &&
                          reader->sampleRate <= highestSampleRate && reader->numChannels > 0 &&
                          reader->lengthInSamples > 0;
    if (!isUsable) {
        reader.reset();
        return TrackProblem::unreadable;
    }
    if (reader->lengthInSamples > BackingTrack::maximumFrames) {
        reader.reset();
        return TrackProblem::tooLong;
    }
    isLengthReliable = !file.hasFileExtension("mp3");
    buffer.setSize(2, pieceLength);
    return TrackProblem::none;
}

int TrackDecoder::sampleRate() const {
    return reader == nullptr ? 0 : juce::roundToInt(reader->sampleRate);
}

std::int64_t TrackDecoder::expectedLength() const {
    return reader == nullptr ? 0 : reader->lengthInSamples;
}

bool TrackDecoder::canReadMore() const {
    if (position < reader->lengthInSamples) {
        return true;
    }
    // JUCE reads MP3 files well ahead, and adds silence after their real end.
    return !isLengthReliable && (!reader->input->isExhausted() || !isLastPieceSilent);
}

bool TrackDecoder::decodeNext(BackingTrack& track) {
    jassert(reader != nullptr);
    bool isReadable = true;
    if (canReadMore()) {
        const std::int64_t left =
            isLengthReliable ? std::min<std::int64_t>(expectedLength() - position, pieceLength)
                             : mp3PieceLength;
        const int length = static_cast<int>(left);
        // Copies a single channel to both sides, and ignores more than two.
        isReadable = reader->read(&buffer, 0, length, position, true, true);
        if (isReadable) {
            isLastPieceSilent = buffer.getMagnitude(0, length) == 0.0F;
            const auto numSamples = static_cast<std::size_t>(length);
            try {
                if (track.append(
                        std::span{buffer.getReadPointer(0), numSamples},
                        std::span{buffer.getReadPointer(1), numSamples}
                    )) {
                    position += length;
                    return true;
                }
                decodingProblem = TrackProblem::cutOff;
            } catch (const std::bad_alloc&) {
                decodingProblem = TrackProblem::outOfMemory;
            }
        }
    }
    const auto complete = completeShare * static_cast<double>(reader->lengthInSamples);
    if (decodingProblem == TrackProblem::none && static_cast<double>(position) < complete) {
        decodingProblem = position > 0 ? TrackProblem::cutOff : TrackProblem::unreadable;
    }
    track.finish();
    return false;
}

} // namespace valtor::standalone
