#pragma once

#include "engine/core/Quality.h"

namespace valtor::engine {

/// Takes a unit from one quality to another while it plays. The unit has a circuit
/// for each. The new one first runs unheard until its filters and bias have
/// settled, then it fades in.
class QualityFade {
public:
    void prepare(double sampleRate) noexcept;

    /// Finishes a running change. The next one happens at once, because there is no
    /// sound to fade from.
    void reset() noexcept;

    /// Asks for a quality. Returns true if a change begins, and then the unit must
    /// reset the circuit that is coming. A running change is finished first, so
    /// ask again before every block.
    [[nodiscard]] bool start(Quality wanted) noexcept;

    /// The circuit that is heard, at least in part.
    [[nodiscard]] Quality playing() const noexcept { return current; }

    /// The circuit that will be heard. The same as playing() without a change.
    [[nodiscard]] Quality coming() const noexcept { return next; }

    /// Moves on by one sample and returns the share of the coming circuit, from 0
    /// to 1. Ask for playing() and coming() before this.
    [[nodiscard]] double advance() noexcept {
        hasPlayed = true;
        return samplesLeft == 0 ? 0.0 : advanceChange();
    }

private:
    [[nodiscard]] double advanceChange() noexcept;

    Quality current = Quality::normal;
    Quality next = Quality::normal;
    bool hasPlayed = false;
    int settlingLength = 0;
    int fadeLength = 1;
    int samplesLeft = 0;
};

} // namespace valtor::engine
