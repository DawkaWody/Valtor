#include "engine/dsp/Oversampler.h"

namespace valtor::engine {

namespace {

// Elliptic designs calculated for this project. At 44.1 kHz both leave sound up
// to 20 kHz unchanged and reduce everything that would alias onto it.

/// 85 dB of rejection, transition from 0.2268 to 0.2732 of the higher rate.
constexpr HalfBandFilter<8>::Coefficients steepCoefficients{
    0.05366235613127,
    0.19358800109755,
    0.37255923455588,
    0.54696963722849,
    0.69329154475332,
    0.80690882573302,
    0.89414371658435,
    0.9659202226651,
};

/// 81 dB of rejection, transition from 0.1134 to 0.3866 of the higher rate.
constexpr HalfBandFilter<4>::Coefficients gentleCoefficients{
    0.06476852781382,
    0.24023298907342,
    0.4904959174145,
    0.80477096898431,
};

} // namespace

Oversampler::Oversampler() noexcept
    : outerUp(steepCoefficients)
    , outerDown(steepCoefficients)
    , innerUp(gentleCoefficients)
    , innerDown(gentleCoefficients) {}

void Oversampler::reset() noexcept {
    outerUp.reset();
    outerDown.reset();
    innerUp.reset();
    innerDown.reset();
}

} // namespace valtor::engine
