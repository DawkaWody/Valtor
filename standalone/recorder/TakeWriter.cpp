#include "standalone/recorder/TakeWriter.h"

#include <utility>

namespace valtor::standalone {

namespace {

constexpr int bitsPerSample = 32;

/// Asks the system to put a finished file on the disk now.
void secureFile(const juce::File& file) {
    juce::FileOutputStream stream{file};
    stream.flush();
}

} // namespace

TakeWriter::SoundFile::SoundFile(const juce::File& file, double sampleRate, int numChannels) {
    auto newStream = std::make_unique<juce::FileOutputStream>(file);
    if (newStream->failedToOpen()) {
        return;
    }
    stream = newStream.get();
    std::unique_ptr<juce::OutputStream> output = std::move(newStream);
    writer = juce::WavAudioFormat{}.createWriterFor(
        output,
        juce::AudioFormatWriterOptions{}
            .withSampleRate(sampleRate)
            .withNumChannels(numChannels)
            .withBitsPerSample(bitsPerSample)
            .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint)
    );
}

bool TakeWriter::SoundFile::write(const float* const* channels, int numSamples) const {
    return writer != nullptr &&
           writer->writeFromFloatArrays(channels, writer->getNumChannels(), numSamples) &&
           stream->getStatus().wasOk();
}

bool TakeWriter::SoundFile::secure() const {
    if (writer == nullptr) {
        return false;
    }
    // The samples first. Otherwise a power cut could leave a header that promises more
    // than there is.
    stream->flush();
    if (stream->getStatus().failed() || !writer->flush()) {
        return false;
    }
    stream->flush();
    return stream->getStatus().wasOk();
}

TakeWriter::TakeWriter(const RecordingFiles& files, double sampleRate, FreeSpace freeSpace)
    : location(files.dry.getParentDirectory())
    , freeSpaceOf(std::move(freeSpace))
    , samplesPerSecond(juce::jmax(1, juce::roundToInt(sampleRate)))
    , dryFile(files.dry, sampleRate, 1)
    , wetFile(files.wet, sampleRate, numWetChannels) {
    for (const auto& file : files.others) {
        secureFile(file);
    }
    secure();
}

void TakeWriter::write(const float* dry, const float* const* wet, int numSamples) {
    if (currentStatus != Status::good) {
        return;
    }
    if (!dryFile.write(&dry, numSamples) || !wetFile.write(wet, numSamples)) {
        currentStatus = Status::failed;
        return;
    }
    samplesWritten += numSamples;
    if (samplesWritten - samplesSecured >= samplesPerSecond) {
        secure();
    }
}

void TakeWriter::secure() {
    if (currentStatus == Status::failed) {
        return;
    }
    const bool isDrySafe = dryFile.secure();
    const bool isWetSafe = wetFile.secure();
    samplesSecured = samplesWritten;
    if (!isDrySafe || !isWetSafe) {
        currentStatus = Status::failed;
    } else if (freeSpaceOf(location) < reservedBytes) {
        currentStatus = Status::diskFull;
    }
}

} // namespace valtor::standalone
