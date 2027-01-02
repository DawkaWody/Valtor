#pragma once

#include "engine/dsp/OnePoleHighPass.h"
#include "engine/dsp/OnePoleLowPass.h"

#include <cstddef>

namespace valtor::engine {

/// The output transformers to choose from. The order is saved in presets and never
/// changes.
enum class TransformerKind { fullRange, vintage, small };
inline constexpr std::size_t numTransformerKinds = 3;

/// The output transformer of a tube amp for one channel, where 1 is full power.
///
/// A full-range one only blocks DC. Smaller ones lose bass and the highest treble, and
/// their core saturates: by Faraday's law, its magnetic flux is the voltage added up over
/// time, so low notes fill the core first. Near saturation, the magnetising current rises
/// steeply and takes the voltage away. We approximate that rise with the fifth power.
class OutputTransformer {
public:
    explicit OutputTransformer(TransformerKind transformerKind) noexcept
        : kind(transformerKind) {}

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    [[nodiscard]] double process(double input) noexcept {
        return kind == TransformerKind::fullRange ? dcBlocker.process(input)
                                                  : treble.process(processCore(input));
    }

private:
    [[nodiscard]] double processCore(double input) noexcept {
        const double squared = flux * flux;
        const double output = input - flux * (bassLoss + squared * squared);
        flux += output * fluxStep;
        return output;
    }

    TransformerKind kind;
    OnePoleHighPass dcBlocker;
    OnePoleLowPass treble;
    /// 1 when the core is so full that it takes all of the voltage at full power.
    double flux = 0.0;
    double fluxStep = 0.0;
    double bassLoss = 0.0;
};

} // namespace valtor::engine
