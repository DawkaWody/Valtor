#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/SmoothedValue.h"

namespace valtor::engine {

/// Turns the signal up or down without colouring it.
class LevelUnit final : public Unit {
public:
    enum Parameter : int { level };

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    SmoothedValue gain{1.0F};
};

} // namespace valtor::engine
