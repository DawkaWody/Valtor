#include "standalone/recorder/TakeExporter.h"

#include "standalone/recorder/TakeReader.h"

#include <algorithm>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr int blockSize = 512;
constexpr int numOutputChannels = 2;
/// Echoes and reverb count as finished below -80 dB...
constexpr float quietGain = 1.0e-4F;
/// ...if nothing louder follows for longer than the slowest echo takes.
constexpr double quietSeconds = 2.0;
constexpr double longestTailSeconds = 30.0;
/// How much of a tail that never ends is faded out.
constexpr double tailFadeSeconds = 5.0;
constexpr int waitForThreadMs = 10000;

/// Tells a processor that a song with one tempo starts together with the take, for as
/// long as this object exists.
class TakePlayHead final : public juce::AudioPlayHead {
public:
    TakePlayHead(juce::AudioProcessor& processorToTell, double tempo, double sampleRate)
        : processor(processorToTell)
        , beatsPerMinute(tempo)
        , beatsPerSample(tempo / (60.0 * sampleRate)) {
        processor.setPlayHead(this);
    }

    ~TakePlayHead() override { processor.setPlayHead(nullptr); }

    void setSample(juce::int64 newSample) { sample = newSample; }

    [[nodiscard]] juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo position;
        position.setBpm(beatsPerMinute);
        position.setPpqPosition(static_cast<double>(sample) * beatsPerSample);
        position.setIsPlaying(true);
        return position;
    }

private:
    juce::AudioProcessor& processor;
    double beatsPerMinute;
    double beatsPerSample;
    juce::int64 sample = 0;

    JUCE_DECLARE_NON_COPYABLE(TakePlayHead)
};

} // namespace

enum class TailState { continues, finished, failed };

/// The new file, which replaces an existing one only once it is complete.
class TakeExporter::Output {
public:
    Output(const juce::File& destination, double sampleRate)
        : temporary(destination)
        , quiet(numOutputChannels, juce::roundToInt(quietSeconds * sampleRate)) {
        std::unique_ptr<juce::OutputStream> stream = temporary.getFile().createOutputStream();
        const bool isFlacFile = isFlac(destination);
        using SampleFormat = juce::AudioFormatWriterOptions::SampleFormat;
        const auto options =
            juce::AudioFormatWriterOptions{}
                .withSampleRate(sampleRate)
                .withNumChannels(numOutputChannels)
                .withBitsPerSample(isFlacFile ? 24 : 32)
                .withSampleFormat(
                    isFlacFile ? SampleFormat::integral : SampleFormat::floatingPoint
                );
        if (stream != nullptr) {
            writer = isFlacFile ? juce::FlacAudioFormat{}.createWriterFor(stream, options)
                                : juce::WavAudioFormat{}.createWriterFor(stream, options);
        }
    }

    [[nodiscard]] bool isOpen() const { return writer != nullptr; }

    [[nodiscard]] bool write(const juce::AudioBuffer<float>& sound, int start, int numSamples) {
        loudest = std::max(loudest, sound.getMagnitude(start, numSamples));
        numWritten += numSamples;
        return numSamples == 0 || writer->writeFromAudioSampleBuffer(sound, start, numSamples);
    }

    /// Writes what follows the end of the take, until it has been quiet for a while. The
    /// quiet end itself is left out.
    [[nodiscard]] TailState
    writeTail(const juce::AudioBuffer<float>& sound, int start, int numSamples) {
        if (sound.getMagnitude(start, numSamples) >= quietGain) {
            const bool isWritten =
                write(quiet, 0, std::exchange(numQuiet, 0)) && write(sound, start, numSamples);
            return isWritten ? TailState::continues : TailState::failed;
        }
        if (numQuiet + numSamples > quiet.getNumSamples()) {
            return TailState::finished;
        }
        for (int channel = 0; channel < numOutputChannels; ++channel) {
            quiet.copyFrom(channel, numQuiet, sound, channel, start, numSamples);
        }
        numQuiet += numSamples;
        return TailState::continues;
    }

    /// Writers don't report a full disk at the very end, so the file is read again.
    [[nodiscard]] bool finish() {
        writer.reset();
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        const std::unique_ptr<juce::AudioFormatReader> written{
            formats.createReaderFor(temporary.getFile().createInputStream())
        };
        return written != nullptr && written->lengthInSamples == numWritten &&
               isLastSampleThere(*written) && temporary.overwriteTargetFileWithTemporary();
    }

    [[nodiscard]] float peak() const { return loudest; }

private:
    [[nodiscard]] bool isLastSampleThere(juce::AudioFormatReader& written) const {
        const auto bytesNeeded = numWritten * numOutputChannels * 4;
        juce::AudioBuffer<float> last{numOutputChannels, 1};
        // A WAV file has a known size. A FLAC file can't be decoded if its end is missing.
        return written.getFormatName().containsIgnoreCase("wav")
                   ? temporary.getFile().getSize() >= bytesNeeded
                   : written.read(&last, 0, 1, numWritten - 1, true, true);
    }

    juce::TemporaryFile temporary;
    std::unique_ptr<juce::AudioFormatWriter> writer;
    juce::int64 numWritten = 0;
    float loudest = 0.0F;
    juce::AudioBuffer<float> quiet;
    int numQuiet = 0;
};

TakeExporter::TakeExporter()
    : Thread("Valtor export") {}

TakeExporter::~TakeExporter() {
    cancel();
    stopThread(waitForThreadMs);
}

bool TakeExporter::isFlac(const juce::File& file) {
    return file.hasFileExtension("flac");
}

void TakeExporter::start(const Job& newJob) {
    if (isRunning()) {
        return;
    }
    stopThread(waitForThreadMs);
    job = newJob;
    processor = job.rig.isEmpty() ? nullptr : std::make_unique<plugin::ValtorProcessor>();
    result.reset();
    currentProgress = 0.0;
    shouldCancel = false;
    running = true;
    startThread(Priority::low);
}

std::optional<TakeExporter::Result> TakeExporter::takeResult() {
    if (isRunning()) {
        return std::nullopt;
    }
    processor.reset();
    return std::exchange(result, std::nullopt);
}

void TakeExporter::run() {
    Result ended{.status = Result::Status::cannotRead, .peak = 0.0F, .file = job.destination};
    if (const auto reader = openSoundFile(job.source)) {
        Output output{job.destination, reader->sampleRate};
        ended.status = output.isOpen() ? exportSound(*reader, output) : Result::Status::cannotWrite;
        ended.peak = output.peak();
    }
    result = ended;
    running = false;
}

TakeExporter::Result::Status
TakeExporter::exportSound(juce::AudioFormatReader& reader, Output& output) {
    const bool isWritten =
        processor == nullptr ? copySound(reader, output) : playThroughRig(reader, output);
    if (shouldCancel) {
        return Result::Status::cancelled;
    }
    return isWritten && output.finish() ? Result::Status::done : Result::Status::cannotWrite;
}

bool TakeExporter::copySound(juce::AudioFormatReader& reader, Output& output) {
    juce::AudioBuffer<float> buffer{numOutputChannels, blockSize};
    for (juce::int64 start = 0; start < reader.lengthInSamples && !shouldCancel;
         start += blockSize) {
        const int numSamples =
            static_cast<int>(std::min<juce::int64>(blockSize, reader.lengthInSamples - start));
        reader.read(&buffer, 0, numSamples, start, true, true);
        if (!output.write(buffer, 0, numSamples)) {
            return false;
        }
        currentProgress = static_cast<double>(start) / static_cast<double>(reader.lengthInSamples);
    }
    return true;
}

bool TakeExporter::playThroughRig(juce::AudioFormatReader& reader, Output& output) {
    processor->setNonRealtime(true);
    processor->setStateInformation(job.rig.getData(), static_cast<int>(job.rig.getSize()));
    processor->prepareToPlay(reader.sampleRate, blockSize);
    TakePlayHead playHead{*processor, job.beatsPerMinute, reader.sampleRate};

    const auto length = reader.lengthInSamples;
    const auto longest = length + static_cast<juce::int64>(longestTailSeconds * reader.sampleRate);
    juce::AudioBuffer<float> buffer{numOutputChannels, blockSize};
    juce::MidiBuffer midi;
    // The rig answers late by its delay. That part is left out.
    auto position = -juce::int64{processor->getLatencySamples()};
    for (juce::int64 start = 0; position < longest && !shouldCancel; start += blockSize) {
        buffer.clear();
        const auto numGuitar = std::clamp<juce::int64>(length - start, 0, blockSize);
        reader.read(&buffer, 0, static_cast<int>(numGuitar), start, true, false);
        playHead.setSample(start);
        processor->processBlock(buffer, midi);

        const int first = static_cast<int>(std::clamp<juce::int64>(-position, 0, blockSize));
        const int numSamples = blockSize - first;
        const auto place = std::exchange(position, position + blockSize) + first;
        if (place < length) {
            if (!output.write(buffer, first, numSamples)) {
                return false;
            }
            currentProgress =
                static_cast<double>(std::max<juce::int64>(place, 0)) / static_cast<double>(length);
            continue;
        }
        const double secondsLeft = static_cast<double>(longest - place) / reader.sampleRate;
        buffer.applyGain(static_cast<float>(std::min(1.0, secondsLeft / tailFadeSeconds)));
        const auto tail = output.writeTail(buffer, first, numSamples);
        if (tail != TailState::continues) {
            return tail == TailState::finished;
        }
    }
    return true;
}

} // namespace valtor::standalone
