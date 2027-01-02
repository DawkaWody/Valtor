#pragma once

#include "engine/core/AudioBlock.h"
#include "engine/dsp/Biquad.h"
#include "model/variations/TestRiff.h"

#include <array>
#include <cstddef>
#include <vector>

namespace valtor::model {

/// What was measured of a sound: how loud it is, and how its energy spreads over time
/// and pitch.
struct SoundPrint {
    bool isFinite = true;
    /// The highest sample, in dB.
    double peakDb = 0.0;
    /// Loudness while playing normally and while playing hard, roughly as ears weigh it.
    double normalDb = 0.0;
    double hardDb = 0.0;
    /// The level of each pitch range in each moment, relative to the normal loudness.
    std::vector<double> shape;
};

/// How much louder a sound is than another, in dB. Playing hard may gain a little
/// more, because a cleaner sound squashes loud notes less.
[[nodiscard]] double excessLoudness(const SoundPrint& sound, const SoundPrint& reference);

/// The average difference in dB between two sounds, without their difference in
/// loudness, wherever one of them can be heard.
[[nodiscard]] double differenceBetween(const SoundPrint& first, const SoundPrint& second);

/// Measures the sound that a rig makes of the test riff.
class SoundMeasurement {
public:
    explicit SoundMeasurement(const TestRiff& testRiff);

    /// Adds the next block of stereo sound.
    void add(engine::AudioBlock block);

    [[nodiscard]] SoundPrint result() const;

private:
    static constexpr std::size_t numChannels = 2;
    static constexpr std::size_t numBands = 10;
    static constexpr std::size_t numMoments = 12;

    struct Channel {
        engine::Biquad lowCut;
        engine::Biquad trebleBoost;
        std::array<engine::Biquad, numBands> bands;
    };

    void addSample(Channel& channel, float sample);

    const TestRiff& riff;
    std::array<Channel, numChannels> channels;
    std::array<double, numBands * numMoments> energies{};
    double normalEnergy = 0.0;
    double hardEnergy = 0.0;
    double peak = 0.0;
    bool isFinite = true;
    std::size_t position = 0;
};

} // namespace valtor::model
