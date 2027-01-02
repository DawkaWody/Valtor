#pragma once

#include "engine/dsp/DiodePair.h"

#include <array>

namespace valtor::engine {

/// Turns one kind of clipping diode gradually into another, so that the change doesn't
/// click. Also evens out the level, because each kind clips at another voltage.
class DiodeSwitch {
public:
    /// The gain that each kind needs to sound about as loud as silicon.
    using MakeUpGains = std::array<double, numDiodeKinds>;

    explicit DiodeSwitch(const MakeUpGains& makeUpGains) noexcept;

    void prepare(double sampleRate) noexcept;

    /// Jumps to the chosen diodes.
    void reset() noexcept;

    /// Takes the value of the diodeParameter.
    void choose(float value) noexcept;

    [[nodiscard]] bool isMoving() const noexcept { return samplesLeft > 0; }

    /// Moves on by one sample while isMoving().
    void advance() noexcept;

    [[nodiscard]] const DiodePair& pair() const noexcept { return now.pair; }

    [[nodiscard]] double makeUpGain() const noexcept { return now.gain; }

private:
    struct State {
        DiodePair pair;
        double gain;
    };

    MakeUpGains gains;
    State from;
    State to;
    State now;
    int rampLength = 1;
    int samplesLeft = 0;
};

} // namespace valtor::engine
