#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/AllpassDiffuser.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/FeedbackDelayNetwork.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>

namespace valtor::engine {

/// The sound of playing in a room, from a small booth to a large live room.
class RoomReverbUnit final : public Unit {
public:
    enum Parameter : int { size, decay, damping, mix };

    RoomReverbUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    struct InputSide {
        Biquad lowCut;
        AllpassDiffuser diffuser;

        [[nodiscard]] float process(float input) noexcept;
    };

    std::array<InputSide, 2> inputs;
    FeedbackDelayNetwork tail;
    SmoothedValue mixAmount{0.0F};
};

} // namespace valtor::engine
