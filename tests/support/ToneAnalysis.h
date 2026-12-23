#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "tests/support/TestAudio.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <span>
#include <vector>

namespace valtor::tests {

/// Settings of a test tone. Even numbers of Hz fit exactly into the measured half
/// second, so harmonics don't smear into each other.
struct Tone {
    double frequency;
    double amplitude;
    double sampleRate = 48000.0;
};

/// Plays a mono tone through a prepared unit. Returns half a second of output, after
/// half a second in which filters and bias settle.
[[nodiscard]] inline std::vector<float> playTone(engine::Unit& unit, const Tone& tone) {
    constexpr int blockSize = 50;
    const int numSamples = static_cast<int>(tone.sampleRate) / 2;
    std::vector<float> output;
    output.reserve(static_cast<std::size_t>(numSamples));
    for (int start = 0; start < 2 * numSamples; start += blockSize) {
        TestAudio audio{1, blockSize};
        for (int i = 0; i < blockSize; ++i) {
            const double cycles = tone.frequency * (start + i) / tone.sampleRate;
            audio.channel(0)[static_cast<std::size_t>(i)] =
                static_cast<float>(tone.amplitude * std::sin(2.0 * std::numbers::pi * cycles));
        }
        unit.process(audio.block());
        if (start >= numSamples) {
            output.insert(output.end(), audio.channel(0).begin(), audio.channel(0).end());
        }
    }
    return output;
}

/// Amplitude of one frequency in a sound that lasts a whole number of its cycles.
[[nodiscard]] inline double
amplitudeAt(std::span<const float> samples, double frequency, double sampleRate) {
    std::complex<double> sum;
    const auto step = std::polar(1.0, -2.0 * std::numbers::pi * frequency / sampleRate);
    std::complex<double> phase{1.0, 0.0};
    for (const float sample : samples) {
        sum += static_cast<double>(sample) * phase;
        phase *= step;
    }
    return 2.0 * std::abs(sum) / static_cast<double>(samples.size());
}

/// Total harmonic distortion as a share of the fundamental, up to 20 kHz.
[[nodiscard]] inline double
totalHarmonicDistortion(std::span<const float> samples, const Tone& tone) {
    constexpr double highestFrequency = 20000.0;
    double sumOfSquares = 0.0;
    const int highestHarmonic = static_cast<int>(highestFrequency / tone.frequency);
    for (int harmonic = 2; harmonic <= highestHarmonic; ++harmonic) {
        const double amplitude = amplitudeAt(samples, harmonic * tone.frequency, tone.sampleRate);
        sumOfSquares += amplitude * amplitude;
    }
    return std::sqrt(sumOfSquares) / amplitudeAt(samples, tone.frequency, tone.sampleRate);
}

[[nodiscard]] inline double rootMeanSquare(std::span<const float> samples) {
    double sumOfSquares = 0.0;
    for (const float sample : samples) {
        sumOfSquares += static_cast<double>(sample) * static_cast<double>(sample);
    }
    return std::sqrt(sumOfSquares / static_cast<double>(samples.size()));
}

[[nodiscard]] inline double mean(std::span<const float> samples) {
    double sum = 0.0;
    for (const float sample : samples) {
        sum += static_cast<double>(sample);
    }
    return sum / static_cast<double>(samples.size());
}

/// Peak of everything above 5 kHz in the second half of a sound. Clicks and zipper noise contain a
/// lot of it, while a low test tone and its smooth changes contain almost none.
[[nodiscard]] inline double clickLevel(std::span<const float> samples, double sampleRate) {
    engine::Biquad first;
    engine::Biquad second;
    const auto highPass = engine::BiquadCoefficients::highPass(sampleRate, 5000.0, 0.7);
    first.setCoefficients(highPass);
    second.setCoefficients(highPass);
    double peak = 0.0;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double output = second.process(first.process(samples[i]));
        if (i > samples.size() / 2) {
            peak = std::max(peak, std::abs(output));
        }
    }
    return peak;
}

/// Plays a tone while one knob jumps between two values every 1/8 second.
[[nodiscard]] inline std::vector<float>
playToneWithKnobJumps(engine::Unit& unit, const Tone& tone, int parameter, float low, float high) {
    constexpr int numJumps = 16;
    const int numSamples = static_cast<int>(tone.sampleRate) / 8;
    std::vector<float> output;
    for (int jump = 0; jump < numJumps; ++jump) {
        unit.setParameter(parameter, jump % 2 == 0 ? low : high);
        TestAudio audio{1, numSamples};
        for (int i = 0; i < numSamples; ++i) {
            const double cycles = tone.frequency * (jump * numSamples + i) / tone.sampleRate;
            audio.channel(0)[static_cast<std::size_t>(i)] =
                static_cast<float>(tone.amplitude * std::sin(2.0 * std::numbers::pi * cycles));
        }
        unit.process(audio.block());
        output.insert(output.end(), audio.channel(0).begin(), audio.channel(0).end());
    }
    return output;
}

[[nodiscard]] inline double decibels(double ratio) {
    return 20.0 * std::log10(ratio);
}

} // namespace valtor::tests
