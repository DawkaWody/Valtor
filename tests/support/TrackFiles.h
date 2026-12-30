#pragma once

#include "tests/support/Mp3Tone.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace valtor::tests {

inline juce::File toFile(const std::filesystem::path& path) {
    return juce::File{juce::String::fromUTF8(path.string().c_str())};
}

/// A sine that starts at zero.
inline std::vector<float> trackTone(double frequency, double sampleRate, double seconds) {
    std::vector<float> samples(static_cast<std::size_t>(seconds * sampleRate));
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double angle = 2.0 * std::numbers::pi * frequency * static_cast<double>(i);
        samples[i] = static_cast<float>(0.5 * std::sin(angle / sampleRate));
    }
    return samples;
}

/// Writes a track with one of JUCE's encoders, chosen by the file's ending.
inline void writeTrack(
    const juce::File& file,
    double sampleRate,
    const std::vector<float>& left,
    const std::vector<float>& right,
    int bitsPerSample = 24
) {
    std::unique_ptr<juce::AudioFormat> format = std::make_unique<juce::WavAudioFormat>();
    if (file.hasFileExtension("flac")) {
        format = std::make_unique<juce::FlacAudioFormat>();
    } else if (file.hasFileExtension("ogg")) {
        format = std::make_unique<juce::OggVorbisAudioFormat>();
    }
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
    // The best quality of OGG. The other encoders only offer one.
    const int quality = juce::jmax(0, format->getQualityOptions().size() - 1);
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate(sampleRate)
                             .withNumChannels(2)
                             .withBitsPerSample(bitsPerSample)
                             .withQualityOptionIndex(quality);
    const auto writer = format->createWriterFor(stream, options);
    REQUIRE(writer != nullptr);
    const std::array<const float*, 2> channels{left.data(), right.data()};
    REQUIRE(writer->writeFromFloatArrays(channels.data(), 2, static_cast<int>(left.size())));
}

inline void writeMp3Tone(const juce::File& file) {
    juce::FileOutputStream stream{file};
    const juce::String text{mp3Tone.data(), mp3Tone.size()};
    REQUIRE(juce::Base64::convertFromBase64(stream, text));
}

} // namespace valtor::tests
