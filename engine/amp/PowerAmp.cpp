#include "engine/amp/PowerAmp.h"

#include "engine/dsp/RootFinding.h"

#include <algorithm>
#include <cmath>

namespace valtor::engine {

namespace {

constexpr double supplyVolts = 400.0;
constexpr double biasVolts = -38.0;
/// Load seen by one tube: a quarter of the transformer's 4 kOhm between plates.
constexpr double loadOhms = 1000.0;
constexpr double maximumGridVolts = 120.0;
constexpr std::size_t numTablePoints = 2049;

constexpr double presenceFrequency = 4000.0;
constexpr double presenceMaximumDb = 9.0;

constexpr double transformerLowFrequency = 12.0;
constexpr double sagAttackSeconds = 0.015;
constexpr double sagReleaseSeconds = 0.12;

/// Koren's plate current equation with his 6L6GC parameters.
double korenPentodeCurrent(double plateVolts, double gridVolts) {
    constexpr double mu = 8.7;
    constexpr double exponent = 1.35;
    constexpr double kg1 = 1460.0;
    constexpr double kp = 48.0;
    constexpr double kvb = 12.0;
    constexpr double screenVolts = supplyVolts;
    const double inner = kp * (1.0 / mu + gridVolts / screenVolts);
    const double effectiveVolts = screenVolts / kp * std::log1p(std::exp(inner));
    return 2.0 * std::pow(effectiveVolts, exponent) / kg1 *
           std::atan(std::max(plateVolts, 0.0) / kvb);
}

/// Grid current holds the grid back once it turns positive.
double heldBack(double gridVolts) {
    constexpr double remainingShare = 0.05;
    return gridVolts > 0.0 ? gridVolts * remainingShare : gridVolts;
}

/// Voltage across half of the transformer, where both tubes and the load agree.
double loadVolts(double gridVolts) {
    const double pushGrid = heldBack(biasVolts + gridVolts);
    const double pullGrid = heldBack(biasVolts - gridVolts);
    return findRootOfRising(-supplyVolts, supplyVolts, [&](double volts) {
        return volts - loadOhms * (korenPentodeCurrent(supplyVolts - volts, pushGrid) -
                                   korenPentodeCurrent(supplyVolts + volts, pullGrid));
    });
}

LookupCurve makePushPullTable() {
    const double fullPowerVolts = loadVolts(maximumGridVolts);
    return {0.0, maximumGridVolts, numTablePoints, [&](double gridVolts) {
                return gridVolts == 0.0 ? 0.0 : loadVolts(gridVolts) / fullPowerVolts;
            }};
}

} // namespace

PushPullCurve::PushPullCurve()
    : curve(makePushPullTable()) {}

PowerAmp::PowerAmp(const PushPullCurve& pushPullCurve) noexcept
    : curve(&pushPullCurve) {}

void PowerAmp::prepare(double sampleRate) noexcept {
    highs.prepare(sampleRate, presenceFrequency);
    transformer.prepare(sampleRate, transformerLowFrequency);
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
