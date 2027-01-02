#include "engine/amp/PowerAmp.h"

#include "engine/dsp/RootFinding.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace valtor::engine {

namespace {

constexpr double maximumGridVolts = 120.0;

/// The bias voltage at each position compared with the normal one, from barely conducting
/// to class A. An estimate of what such tubes survive, and a little beyond.
constexpr std::array<double, PushPullCurve::numBiasPositions> biasFactors{
    1.25, 1.12, 1.0, 0.87, 0.75
};
constexpr std::size_t normalBiasPosition = 2;
constexpr std::size_t numNormalPoints = 2049;
/// Enough for a smooth sound, and ready in half the time.
constexpr std::size_t numOtherPoints = 1025;

constexpr double presenceFrequency = 4000.0;
constexpr double presenceMaximumDb = 9.0;

constexpr double sagAttackSeconds = 0.015;
constexpr double sagReleaseSeconds = 0.12;

/// The part of Koren's plate current equation that the plate voltage doesn't change.
double gridPart(const PowerTubeModel& tube, double screenVolts, double gridVolts) {
    const double inner = tube.kp * (1.0 / tube.mu + gridVolts / screenVolts);
    const double effectiveVolts = screenVolts / tube.kp * std::log1p(std::exp(inner));
    return 2.0 * std::pow(effectiveVolts, tube.exponent) / tube.kg1;
}

double platePart(const PowerTubeModel& tube, double plateVolts) {
    return std::atan(std::max(plateVolts, 0.0) / tube.kvb);
}

/// Grid current holds the grid back once it turns positive.
double heldBack(double gridVolts) {
    constexpr double remainingShare = 0.05;
    return gridVolts > 0.0 ? gridVolts * remainingShare : gridVolts;
}

/// Voltage across half of the transformer, where both tubes and the load agree.
double loadVolts(const PowerTubeModel& tube, double biasVolts, double gridVolts) {
    const double push = gridPart(tube, tube.supplyVolts, heldBack(biasVolts + gridVolts));
    const double pull = gridPart(tube, tube.supplyVolts, heldBack(biasVolts - gridVolts));
    return findRootOfRising(-tube.supplyVolts, tube.supplyVolts, [&](double volts) {
        return volts - tube.loadOhms * (push * platePart(tube, tube.supplyVolts - volts) -
                                        pull * platePart(tube, tube.supplyVolts + volts));
    });
}

LookupCurve makePushPullTable(const PowerTubeModel& tube, std::size_t biasPosition) {
    const double biasVolts = biasFactors[biasPosition] * tube.biasVolts;
    const double fullPowerVolts = loadVolts(tube, tube.biasVolts, maximumGridVolts);
    const auto numPoints = biasPosition == normalBiasPosition ? numNormalPoints : numOtherPoints;
    return {0.0, maximumGridVolts, numPoints, [&](double gridVolts) {
                const double volts = loadVolts(tube, biasVolts, tube.gridShare * gridVolts);
                return gridVolts == 0.0 ? 0.0 : tube.powerShare * (volts / fullPowerVolts);
            }};
}

} // namespace

double powerTubePlateCurrent(
    const PowerTubeModel& tube, double screenVolts, double plateVolts, double gridVolts
) {
    return gridPart(tube, screenVolts, gridVolts) * platePart(tube, plateVolts);
}

PushPullCurve::PushPullCurve(PowerTube tube) {
    curves.reserve(numBiasPositions);
    for (std::size_t position = 0; position < numBiasPositions; ++position) {
        curves.push_back(makePushPullTable(modelOf(tube), position));
    }
}

PushPullCurve::AtBias PushPullCurve::at(double bias) const noexcept {
    const double position = bias * static_cast<double>(numBiasPositions - 1);
    const auto index = std::min(static_cast<std::size_t>(position), numBiasPositions - 1);
    AtBias result;
    result.colder = &curves[index];
    result.warmer = &curves[std::min(index + 1, numBiasPositions - 1)];
    result.warmerShare = position - static_cast<double>(index);
    return result;
}

PowerAmp::PowerAmp(const PushPullCurve& pushPullCurve, TransformerKind transformerKind) noexcept
    : curve(&pushPullCurve)
    , curveAtBias(pushPullCurve.at(PushPullCurve::normalBias))
    , transformer(transformerKind) {}

void PowerAmp::prepare(double sampleRate) noexcept {
    highs.prepare(sampleRate, presenceFrequency);
    transformer.prepare(sampleRate);
    sagAttack = 1.0 - std::exp(-1.0 / (sagAttackSeconds * sampleRate));
    sagRelease = 1.0 - std::exp(-1.0 / (sagReleaseSeconds * sampleRate));
    reset();
}

void PowerAmp::reset() noexcept {
    highs.reset();
    transformer.reset();
    load = 0.0;
}

void PowerAmp::setPresence(double amount) noexcept {
    presenceGain = std::pow(10.0, presenceMaximumDb * amount / 20.0) - 1.0;
}

} // namespace valtor::engine
