// Sources of the acoustics:
//
// [1] W. Etter, "Adaptive distance and near-field compensation applied to
//     microphones", IEEE WASPAA 2013, equations 9 to 11: the bass boost of a
//     directional microphone close to a small source (the proximity effect).
// [2] S. Inglis, "Proximity Effect", Sound On Sound, November 2021: near a
//     loudspeaker the boost stops growing, because the source is no longer small.
// [3] L. Kinsler et al., "Fundamentals of Acoustics", on the near field of a
//     circular piston: a microphone hears the nearest part first and more
//     distant parts later, which cancels some frequencies.
// [4] D. Greeves, "Understanding & Recording Guitar Speakers", Sound On Sound,
//     February 2012: guitar cones break up into independent areas, so they are
//     far from an ideal piston.
//
// From these come the shape of the bass boost, the falling of sound level with
// distance and the arrival times. Constants marked "estimate" are our own
// choices by judgement. Nothing here was measured on a product.

#include "engine/cab/MicrophoneModel.h"

#include "engine/cab/ImpulseResponse.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr double pi = std::numbers::pi;
constexpr double speedOfSoundCm = 34300.0;

/// Moving part of a typical 12-inch speaker (estimate).
constexpr double coneRadiusCm = 13.0;

/// The far side of the cone as the approved cabinet sound has it: 28 samples at
/// 96 kHz later, which is 10 cm, and with this gain (both estimates).
constexpr double defaultFarPathCm = 28.0 / 96000.0 * speedOfSoundCm;
constexpr double defaultFarGain = 0.16;

/// An ideal cone would cancel itself almost completely at some places. The parts
/// of a guitar speaker's cone move independently [4], so this exponent keeps the
/// far side weaker than distance alone would (estimate).
constexpr double farLevelExponent = 0.6;

/// Highs come mostly from the middle of the cone, an area of about this radius
/// (estimate).
constexpr double trebleSourceRadiusCm = 5.0;
/// Distance alone explains only part of the darker sound at the edge. The
/// middle also sends its highs mostly straight ahead (estimate).
constexpr double trebleLossScale = 1.5;
constexpr double trebleFrequency = 2200.0;
constexpr double trebleQ = 0.6;

/// Where the kinds of microphone differ (estimates).
constexpr double presenceFrequency = 3200.0;
constexpr double presenceQ = 0.8;
constexpr double airFrequency = 6000.0;
constexpr double airQ = 0.7;

constexpr double greatestDistanceCm = 30.0;

double positionInCm(const MicrophonePlacement& placement) noexcept {
    return placement.position / 100.0 * coneRadiusCm;
}

/// Where on the cone the far side sits, as a distance from the centre. It
/// follows from the default microphone hearing it 10 cm later.
double farSideRadiusCm() noexcept {
    const double path = defaultMicrophoneDistanceCm + defaultFarPathCm;
    const double sideways =
        std::sqrt(path * path - defaultMicrophoneDistanceCm * defaultMicrophoneDistanceCm);
    return sideways - positionInCm({});
}

/// The way from the far side of the cone to the microphone.
double farPathCm(const MicrophonePlacement& placement) noexcept {
    return std::hypot(placement.distanceCm, positionInCm(placement) + farSideRadiusCm());
}

/// Sound level falls in proportion to distance. The nearest part of the cone is
/// straight in front of the microphone.
double farLevel(const MicrophonePlacement& placement) noexcept {
    return placement.distanceCm / farPathCm(placement);
}

/// Level of the highs compared with a microphone right in front of the centre.
double trebleDb(const MicrophonePlacement& placement) noexcept {
    const double straight = std::hypot(placement.distanceCm, trebleSourceRadiusCm);
    const double slanted = std::hypot(straight, positionInCm(placement));
    return trebleLossScale * 20.0 * std::log10(straight / slanted);
}

/// The proximity effect of a directional microphone in front of a small source
/// is a gain of 1 + corner / s, equation 11 of [1]. A cone is not small, so
/// close to it the distance counts as at least the cone's radius. This makes
/// the boost level off below about 15 cm, as measured in [2].
double proximityCorner(double gradientShare, double distanceCm) noexcept {
    return gradientShare * speedOfSoundCm / std::hypot(distanceCm, coneRadiusCm);
}

/// The proximity effect divided by that of the default microphone, which leaves
/// a gentle bass shelf. Made digital with the bilinear transform.
BiquadCoefficients proximityFilter(
    double sampleRate, const MicrophoneCharacter& character, double distanceCm
) noexcept {
    const double corner = proximityCorner(character.gradientShare, distanceCm);
    const double defaultCorner = proximityCorner(
        characterOf(MicrophoneKind::dynamic).gradientShare, defaultMicrophoneDistanceCm
    );
    const double scale = 2.0 * sampleRate;
    const double divisor = scale + defaultCorner;
    return {
        .b0 = (scale + corner) / divisor,
        .b1 = (corner - scale) / divisor,
        .b2 = 0.0,
        .a1 = (defaultCorner - scale) / divisor,
        .a2 = 0.0,
    };
}

} // namespace

MicrophoneCharacter characterOf(MicrophoneKind kind) noexcept {
    // The patterns are typical of each kind. The levels are estimates of how
    // each differs from a dynamic microphone's raised presence.
    switch (kind) {
    case MicrophoneKind::ribbon:
        return {.gradientShare = 1.0F, .presenceDb = -4.0F, .airDb = -6.0F};
    case MicrophoneKind::condenser:
        return {.gradientShare = 0.5F, .presenceDb = -2.5F, .airDb = 5.0F};
    case MicrophoneKind::dynamic:
        break;
    }
    return {.gradientShare = 0.5F, .presenceDb = 0.0F, .airDb = 0.0F};
}

double travelSeconds(double centimetres) noexcept {
    return centimetres / speedOfSoundCm;
}

double MicrophoneModel::maximumFarSeconds() noexcept {
    // Twice across the cone is more than any path difference.
    return travelSeconds(greatestDistanceCm + 2.0 * coneRadiusCm);
}

void MicrophoneModel::prepare(std::span<const float> coneResponse, double newSampleRate) {
    sampleRate = newSampleRate;
    const auto frequencies = loudnessFrequencies();
    const auto powers = loudnessSpectrum(coneResponse, sampleRate);
    steps.clear();
    for (std::size_t i = 0; i < powers.size(); ++i) {
        const double angle = 2.0 * pi * frequencies[i] / sampleRate;
        steps.push_back({
            .power = powers[i],
            .angle = angle,
            .cosine = std::cos(angle),
            .doubleCosine = std::cos(2.0 * angle),
        });
    }
}

MicrophoneShape MicrophoneModel::shapeFor(
    const MicrophoneCharacter& character, const MicrophonePlacement& placement
) const noexcept {
    MicrophoneShape shape{
        .filters =
            {
                proximityFilter(sampleRate, character, placement.distanceCm),
                BiquadCoefficients::highShelf(
                    sampleRate, trebleFrequency, trebleQ, trebleDb(placement) - trebleDb({})
                ),
                BiquadCoefficients::peak(
                    sampleRate, presenceFrequency, presenceQ, character.presenceDb
                ),
                BiquadCoefficients::highShelf(sampleRate, airFrequency, airQ, character.airDb),
            },
        .farDelaySamples = travelSeconds(farPathCm(placement) - placement.distanceCm) * sampleRate,
        .farGain = defaultFarGain * std::pow(farLevel(placement) / farLevel({}), farLevelExponent),
    };
    // Someone recording would set the preamp again after moving a microphone.
    // Without this, the loudest place would always seem the best.
    shape.gain = 1.0 / loudnessOf(shape);
    return shape;
}

double MicrophoneModel::loudnessOf(const MicrophoneShape& shape) const noexcept {
    double sum = 0.0;
    for (const auto& step : steps) {
        // |b0 + b1 z + b2 z²|² written with cosines, for z on the unit circle.
        const auto squared = [&step](double c0, double c1, double c2) {
            return c0 * c0 + c1 * c1 + c2 * c2 + 2.0 * (c0 * c1 + c1 * c2) * step.cosine +
                   2.0 * c0 * c2 * step.doubleCosine;
        };
        const double far = shape.farGain;
        double power = step.power *
                       (1.0 + far * far + 2.0 * far * std::cos(step.angle * shape.farDelaySamples));
        for (const auto& filter : shape.filters) {
            power *= squared(filter.b0, filter.b1, filter.b2) / squared(1.0, filter.a1, filter.a2);
        }
        sum += power;
    }
    return std::sqrt(sum / static_cast<double>(steps.size()));
}

} // namespace valtor::engine
