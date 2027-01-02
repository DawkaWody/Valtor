#pragma once

#include "engine/amp/CleanPreamp.h"
#include "engine/amp/CrunchPreamp.h"
#include "engine/amp/HighGainPreamp.h"
#include "engine/amp/OutputTransformer.h"
#include "engine/amp/PowerAmp.h"
#include "engine/amp/ToneControls.h"
#include "engine/amp/TubeTypes.h"
#include "engine/core/Quality.h"
#include "engine/dsp/OnePoleLowPass.h"
#include "engine/dsp/Oversampler.h"

#include <array>
#include <cstddef>
#include <span>
#include <variant>

namespace valtor::engine {

/// The preamps to choose from. The order is saved in presets and never changes.
enum class PreampKind { clean, crunch, highGain };
inline constexpr std::size_t numPreampKinds = 3;

/// The parts that a tube amp is built from.
struct AmpParts {
    PreampKind preamp = PreampKind::clean;
    PreampTube preampTube = PreampTube::tube12ax7;
    ToneStackKind toneStack = ToneStackKind::american;
    PowerTube powerTube = PowerTube::tube6l6;
    TransformerKind transformer = TransformerKind::fullRange;
    Quality quality = Quality::normal;

    bool operator==(const AmpParts&) const = default;
};

/// The calculated curves of all tubes. They take long to make and never change, so every
/// amp shares them. Tubes of preamps that an amp doesn't offer are missing.
struct AmpTubes {
    /// Calculates what no amp has needed so far. Never call it on the audio thread.
    [[nodiscard]] static AmpTubes forPreamps(std::span<const PreampKind> preamps);

    std::array<const CleanTubes*, numPreampTubes> clean{};
    std::array<const CrunchTubes*, numPreampTubes> crunch{};
    std::array<const HighGainTubes*, numPreampTubes> highGain{};
    std::array<const PushPullCurve*, numPowerTubes> power{};
};

/// Knobs that need new filter coefficients or are used inside one. From 0 to 1.
struct AmpKnobs {
    double bass;
    double mid;
    double treble;
    double presence;
    double depth;
    double sag;
};

/// A tube amp from the input jack to the output transformer for one channel, built from
/// one choice of parts. Full power is 1. Making one allocates nothing, so parts can change
/// on the audio thread.
class AmpCircuit {
public:
    /// Knobs that change the sound at once, so they move with every sample. Smaller steps
    /// than those of the other knobs keep them from buzzing.
    struct DirectKnobs {
        /// Electrical position of the potentiometer, 0 to 1. So is the master.
        double gain;
        double master;
        /// See PowerAmp.
        double bias;
    };

    /// The tubes must include those of the chosen preamp.
    AmpCircuit(const AmpTubes& tubes, const AmpParts& parts, double sampleRate) noexcept;

    void setKnobs(const AmpKnobs& knobs) noexcept;

    /// Takes and returns one sample at the normal rate.
    [[nodiscard]] double process(double input, const DirectKnobs& knobs) noexcept;

private:
    using Preamp = std::variant<CleanPreamp, CrunchPreamp, HighGainPreamp>;

    [[nodiscard]] static Preamp makePreamp(const AmpTubes& tubes, const AmpParts& parts) noexcept;

    template <typename Callback>
    void withPreamp(Callback callback) noexcept;

    int factor;
    Oversampler oversampler;
    Preamp preamp;
    OnePoleLowPass lows;
    double depthGain = 0.0;
    double preampGain;
    double powerAmpDrive;
    double outputGain;
    PowerAmp powerAmp;
};

} // namespace valtor::engine
