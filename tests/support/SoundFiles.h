#pragma once

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_formats/juce_audio_formats.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

namespace valtor::tests {

[[nodiscard]] inline juce::File toFile(const std::filesystem::path& path) {
    return juce::File{juce::String{path.string()}};
}

/// Writes a 32-bit float WAV file. Every channel has the same length.
inline void writeSound(
    const juce::File& file, const std::vector<std::vector<float>>& channels, double sampleRate
) {
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    REQUIRE(stream != nullptr);
    const auto writer = juce::WavAudioFormat{}.createWriterFor(
        stream,
        juce::AudioFormatWriterOptions{}
            .withSampleRate(sampleRate)
            .withNumChannels(static_cast<int>(channels.size()))
            .withBitsPerSample(32)
            .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint)
    );
    REQUIRE(writer != nullptr);
    std::vector<const float*> pointers;
    pointers.reserve(channels.size());
    for (const auto& channel : channels) {
        pointers.push_back(channel.data());
    }
    REQUIRE(writer->writeFromFloatArrays(
        pointers.data(), static_cast<int>(channels.size()), static_cast<int>(channels[0].size())
    ));
}

/// Reads a whole WAV or FLAC file. Returns no channels if it can't be read.
[[nodiscard]] inline std::vector<std::vector<float>> readSound(const juce::File& file) {
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader{formats.createReaderFor(file)};
    if (reader == nullptr) {
        return {};
    }
    const int length = static_cast<int>(reader->lengthInSamples);
    juce::AudioBuffer<float> buffer{static_cast<int>(reader->numChannels), length};
    reader->read(&buffer, 0, length, 0, true, true);
    std::vector<std::vector<float>> channels;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
        const float* samples = buffer.getReadPointer(channel);
        channels.emplace_back(samples, samples + length);
    }
    return channels;
}

/// Waits for another thread. Gives up after a time that only a hanging one needs.
[[nodiscard]] inline bool waitUntil(const std::function<bool()>& isDone) {
    constexpr int longestWaitMs = 20000;
    for (int waited = 0; waited < longestWaitMs; ++waited) {
        if (isDone()) {
            return true;
        }
        juce::Thread::sleep(1);
    }
    return false;
}

} // namespace valtor::tests
