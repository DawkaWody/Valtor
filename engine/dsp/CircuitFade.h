#pragma once

#include <algorithm>

namespace valtor::engine {

/// Takes a unit from one circuit to another while it plays. Setup says how a circuit is
/// built, for example its quality. The new circuit first runs unheard until its filters
/// and bias have settled, then it fades in.
template <typename Setup>
class CircuitFade {
public:
    explicit CircuitFade(const Setup& initialSetup) noexcept
        : current(initialSetup)
        , next(initialSetup) {}

    void prepare(double newSampleRate) noexcept {
        settlingLength = static_cast<int>(newSampleRate * settlingSeconds);
        fadeLength = std::max(1, static_cast<int>(newSampleRate * fadeSeconds));
        reset();
    }

    /// Finishes a running change. The next one happens at once, because there is no
    /// sound to fade from.
    void reset() noexcept {
        current = next;
        samplesLeft = 0;
        hasPlayed = false;
    }

    /// Asks for a setup. Returns true if a change begins, and then the unit must
    /// reset the circuit that is coming. A running change is finished first, so
    /// ask again before every block.
    [[nodiscard]] bool start(const Setup& wanted) noexcept {
        if (wanted == next || samplesLeft > 0) {
            return false;
        }
        next = wanted;
        if (!hasPlayed) {
            current = wanted;
            return false;
        }
        samplesLeft = settlingLength + fadeLength;
        return true;
    }

    /// The circuit that is heard, at least in part.
    [[nodiscard]] const Setup& playing() const noexcept { return current; }

    /// The circuit that will be heard. The same as playing() without a change.
    [[nodiscard]] const Setup& coming() const noexcept { return next; }

    [[nodiscard]] bool isChanging() const noexcept { return samplesLeft > 0; }

    /// Moves on by one sample and returns the share of the coming circuit, from 0
    /// to 1. Ask for playing(), coming() and isChanging() before this.
    [[nodiscard]] double advance() noexcept {
        hasPlayed = true;
        return samplesLeft == 0 ? 0.0 : advanceChange();
    }

private:
    /// Long enough for the slowest part of an amp, whose supply recovers in 0.12 s.
    static constexpr double settlingSeconds = 0.15;
    static constexpr double fadeSeconds = 0.02;

    [[nodiscard]] double advanceChange() noexcept {
        --samplesLeft;
        if (samplesLeft == 0) {
            current = next;
            return 1.0;
        }
        return std::max(0.0, 1.0 - static_cast<double>(samplesLeft) / fadeLength);
    }

    Setup current;
    Setup next;
    bool hasPlayed = false;
    int settlingLength = 0;
    int fadeLength = 1;
    int samplesLeft = 0;
};

} // namespace valtor::engine
