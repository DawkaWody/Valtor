#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/SmoothedValue.h"

#include <vector>

namespace valtor::engine {

/// Evens out loud and quiet notes and lets them sustain. All channels get the same
/// gain.
class PedalCompressorUnit final : public Unit {
public:
    enum Parameter : int { sustain, attack, level };

    PedalCompressorUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    [[nodiscard]] float detectLevelDb(AudioBlock block, std::size_t sample) noexcept;
    void updateGain(float inputDb, float thresholdDb) noexcept;
    void updateAttack() noexcept;

    double sampleRate = 48000.0;
    float attackMs = 0.0F;
    float attackShare = 1.0F;
    float releaseShare = 1.0F;
    float detectorDecay = 0.0F;

    SmoothedValue threshold;
    SmoothedValue outputGain{1.0F};

    float peak = 0.0F;
    /// Compression and make-up gain together.
    float gainDb = 0.0F;
    /// Removes the constant offset of an audio interface, which must not count as
    /// sound. One for each channel.
    std::vector<Biquad> detectorFilters;
};

} // namespace valtor::engine
