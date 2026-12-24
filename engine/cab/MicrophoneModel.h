#pragma once

#include "engine/dsp/Biquad.h"

#include <array>
#include <span>
#include <vector>

namespace valtor::engine {

/// Kinds of microphone, in the order in which presets store them.
enum class MicrophoneKind {
    dynamic,
    ribbon,
    condenser,
};

/// What makes a kind of microphone sound different, compared with the dynamic
/// one that is part of the built-in cabinet's sound.
struct MicrophoneCharacter {
    /// How much it responds to air movement instead of pressure: 0.5 for a
    /// heart-shaped pattern, 1 for a figure of eight.
    float gradientShare;
    float presenceDb;
    float airDb;
};

[[nodiscard]] MicrophoneCharacter characterOf(MicrophoneKind kind) noexcept;

/// The place of the built-in cabinet's original microphone.
inline constexpr float defaultMicrophonePosition = 40.0F;
inline constexpr float defaultMicrophoneDistanceCm = 2.5F;

struct MicrophonePlacement {
    /// Percent of the way from the centre of the cone to its edge.
    float position = defaultMicrophonePosition;
    float distanceCm = defaultMicrophoneDistanceCm;
};

/// The time sound needs for a distance through air.
[[nodiscard]] double travelSeconds(double centimetres) noexcept;

/// How to turn the sound of the cone into what a microphone picks up: the sound
/// plus an echo from the far side of the cone, then some filters.
struct MicrophoneShape {
    std::array<BiquadCoefficients, 4> filters;
    double farDelaySamples = 0.0;
    double farGain = 0.0;
    /// Makes every shape equally loud.
    double gain = 1.0;
};

/// Works out how a microphone in front of a 12-inch speaker changes the sound.
///
/// It describes changes from the default microphone, for which the filters do
/// nothing. The formulas are explained and their sources named in the .cpp file.
class MicrophoneModel {
public:
    /// Allocates. Needs the response of the cone without its far side.
    void prepare(std::span<const float> coneResponse, double sampleRate);

    /// Doesn't allocate and takes about as long as processing a few dozen
    /// samples, so the audio thread may call it now and then.
    [[nodiscard]] MicrophoneShape shapeFor(
        const MicrophoneCharacter& character, const MicrophonePlacement& placement
    ) const noexcept;

    /// The longest echo from the far side of the cone.
    [[nodiscard]] static double maximumFarSeconds() noexcept;

private:
    /// The cone's power at one frequency, with values that are needed often.
    struct LoudnessStep {
        double power;
        double angle;
        double cosine;
        double doubleCosine;
    };

    [[nodiscard]] double loudnessOf(const MicrophoneShape& shape) const noexcept;

    double sampleRate = 48000.0;
    std::vector<LoudnessStep> steps;
};

} // namespace valtor::engine
