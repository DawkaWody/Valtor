#pragma once

#include "engine/core/Unit.h"

#include <vector>

namespace valtor::engine {

/// Silences the signal while nobody is playing. All channels open and close together.
class NoiseGateUnit final : public Unit {
public:
    enum Parameter : int { threshold, release };

    NoiseGateUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    [[nodiscard]] float detectLevel(AudioBlock block, std::size_t sample) noexcept;
    void updateState(float level) noexcept;
    void updateGain() noexcept;
    void updateReleaseFactor() noexcept;

    double sampleRate = 48000.0;
    float openLevel = 0.0F;
    float closeLevel = 0.0F;
    float releaseMs = 0.0F;

    float attackAmount = 1.0F;
    float releaseFactor = 0.0F;
    int holdLength = 0;

    bool isOpen = false;
    int holdSamplesLeft = 0;
    float gain = 0.0F;

    // The slowly followed constant offset of each channel, which must not count as sound.
    double offsetAmount = 0.0;
    std::vector<double> offsets;
};

} // namespace valtor::engine
