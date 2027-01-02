#pragma once

#include "engine/amp/AmpCircuit.h"
#include "engine/core/Unit.h"
#include "engine/dsp/CircuitFade.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <span>
#include <vector>

namespace valtor::engine {

/// What a parameter of an amp controls.
enum class AmpControl {
    gain,
    master,
    level,
    bass,
    mid,
    treble,
    presence,
    depth,
    bias,
    sag,
    preamp,
    preampTube,
    toneStack,
    powerTube,
    transformer,
};

/// What makes one tube amp different from another.
struct TubeAmpDesign {
    const UnitDescription& description;
    /// One for each parameter, in the same order.
    std::span<const AmpControl> controls;
    /// All preamps that the amp can have.
    std::span<const PreampKind> preamps;
    /// Used for whatever has no parameter.
    AmpParts parts;
    /// How much of its range each potentiometer has passed at the middle of its knob.
    double gainTaper;
    double masterTaper;
};

/// Base class of the amps made from tubes, without their speaker.
///
/// A new part, like a new quality, needs another circuit. The second one of each channel
/// is built from the new parts and runs unheard until it has settled. Then it fades in.
class TubeAmpUnit : public Unit {
public:
    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void setQuality(Quality quality) noexcept override;
    void process(AudioBlock block) noexcept override;

protected:
    /// Everything that the design refers to must have static storage.
    explicit TubeAmpUnit(const TubeAmpDesign& ampDesign);

private:
    using Channel = std::array<AmpCircuit, 2>;

    /// The knobs that only need new filter coefficients. They advance once per
    /// controlInterval, because that calculation is too heavy for every sample.
    struct Positions {
        SmoothedValue bass{0.5F};
        SmoothedValue mid{0.5F};
        SmoothedValue treble{0.5F};
        SmoothedValue presence{0.0F};
        SmoothedValue depth{0.0F};
        SmoothedValue sag{0.5F};

        [[nodiscard]] std::array<SmoothedValue*, 6> all() noexcept {
            return {&bass, &mid, &treble, &presence, &depth, &sag};
        }
    };

    void set(AmpControl control, float value) noexcept;
    void choosePart(AmpControl control, int choice) noexcept;
    void changeParts() noexcept;
    void build(std::size_t circuit, const AmpParts& parts) noexcept;
    void advanceKnobs() noexcept;
    void applyKnobs(std::size_t circuit) noexcept;

    TubeAmpDesign design;
    AmpTubes tubes;
    double currentSampleRate = 0.0;

    std::vector<Channel> channels;
    /// Which of the two circuits plays. The other one is free or coming.
    std::size_t playing = 0;
    AmpParts wantedParts;
    AmpParts builtParts;
    CircuitFade<AmpParts> partsFade;

    SmoothedValue gain{0.0F};
    SmoothedValue master{0.0F};
    SmoothedValue bias{0.5F};
    SmoothedValue level{1.0F};
    Positions positions;
    int samplesUntilControl = 0;
};

} // namespace valtor::engine
