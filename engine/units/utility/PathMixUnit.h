#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/SmoothedValue.h"

namespace valtor::engine {

/// Sets the level and pan of a parallel path. Every path of a split ends with
/// one, so it isn't in the unit registry and can't be added by hand.
class PathMixUnit final : public Unit {
public:
    enum Parameter : int { level, pan };

    /// The path only decides the name. It is 0 or 1.
    explicit PathMixUnit(int pathIndex);

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    const UnitDescription* pathDescription;
    SmoothedValue gain;
    // Both are 1 in the centre.
    SmoothedValue left{1.0F};
    SmoothedValue right{1.0F};
};

} // namespace valtor::engine
