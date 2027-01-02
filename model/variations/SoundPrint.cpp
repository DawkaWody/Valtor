#include "model/variations/SoundPrint.h"

#include <algorithm>
#include <cmath>

namespace valtor::model {

namespace {

using engine::BiquadCoefficients;

constexpr double silentDb = -120.0;
/// How much more than in the original a hard strum and the highest peak may gain.
constexpr double hardAllowanceDb = 2.0;
constexpr double peakAllowanceDb = 3.0;
/// What is this far below the loudness can hardly be heard next to the rest.
constexpr double shapeFloorDb = -50.0;

constexpr double lowestBand = 90.0;
/// Between the centres of two bands, a little more than half an octave.
constexpr double bandRatio = 1.6;
constexpr double bandQ = 1.5;

double energyToDb(double energy, double numSamples) {
    return std::max(silentDb, 10.0 * std::log10(energy / numSamples + 1e-20));
}

/// Lets one pitch range through.
BiquadCoefficients bandPass(double frequency) {
    auto shape = BiquadCoefficients::lowPass(TestRiff::sampleRate, frequency, bandQ);
    // The cookbook's band pass has the same poles, and zeros at 0 Hz and half the rate.
    const double alpha = (1.0 - shape.a2) / (1.0 + shape.a2);
    shape.b0 = alpha / (1.0 + alpha);
    shape.b1 = 0.0;
    shape.b2 = -shape.b0;
    return shape;
}

} // namespace

double excessLoudness(const SoundPrint& sound, const SoundPrint& reference) {
    return std::max(
        {sound.normalDb - reference.normalDb,
         sound.hardDb - reference.hardDb - hardAllowanceDb,
         sound.peakDb - reference.peakDb - peakAllowanceDb}
    );
}

double differenceBetween(const SoundPrint& first, const SoundPrint& second) {
    double sum = 0.0;
    int numAudible = 0;
    for (std::size_t i = 0; i < first.shape.size(); ++i) {
        if (std::max(first.shape[i], second.shape[i]) > shapeFloorDb) {
            sum += std::abs(first.shape[i] - second.shape[i]);
            ++numAudible;
        }
    }
    return numAudible == 0 ? 0.0 : sum / numAudible;
}

SoundMeasurement::SoundMeasurement(const TestRiff& testRiff)
    : riff(testRiff) {
    for (auto& channel : channels) {
        // The same weighting as in the test of the built-in presets' loudness.
        channel.lowCut.setCoefficients(
            BiquadCoefficients::highPass(TestRiff::sampleRate, 60.0, 0.5)
        );
        channel.trebleBoost.setCoefficients(
            BiquadCoefficients::highShelf(TestRiff::sampleRate, 1700.0, 0.7, 4.0)
        );
        double frequency = lowestBand;
        for (auto& band : channel.bands) {
            band.setCoefficients(bandPass(frequency));
            frequency *= bandRatio;
        }
    }
}

void SoundMeasurement::add(engine::AudioBlock block) {
    for (int i = 0; i < block.numSamples(); ++i) {
        for (std::size_t channel = 0; channel < numChannels; ++channel) {
            const auto sample = static_cast<std::size_t>(i);
            addSample(channels[channel], block.channel(static_cast<int>(channel))[sample]);
        }
        ++position;
    }
}

void SoundMeasurement::addSample(Channel& channel, float sample) {
    if (!std::isfinite(sample)) {
        isFinite = false;
        return;
    }
    peak = std::max(peak, static_cast<double>(std::abs(sample)));
    const double weighted = channel.trebleBoost.process(channel.lowCut.process(sample));
    if (position < riff.hardStart) {
        normalEnergy += weighted * weighted;
    } else if (position < riff.hardEnd) {
        hardEnergy += weighted * weighted;
    }
    const auto moment = std::min(numMoments - 1, position * numMoments / riff.samples.size());
    for (std::size_t band = 0; band < numBands; ++band) {
        const double part = channel.bands[band].process(sample);
        energies[moment * numBands + band] += part * part;
    }
}

SoundPrint SoundMeasurement::result() const {
    const auto hardLength = static_cast<double>(riff.hardEnd - riff.hardStart);
    SoundPrint print{
        .isFinite = isFinite,
        .peakDb = energyToDb(peak * peak, 1.0),
        .normalDb = energyToDb(normalEnergy, static_cast<double>(riff.hardStart)),
        .hardDb = energyToDb(hardEnergy, hardLength),
        .shape = {},
    };
    const auto momentLength =
        static_cast<double>(riff.samples.size()) / static_cast<double>(numMoments);
    for (const double energy : energies) {
        print.shape.push_back(
            std::max(shapeFloorDb, energyToDb(energy, momentLength) - print.normalDb)
        );
    }
    return print;
}

} // namespace valtor::model
