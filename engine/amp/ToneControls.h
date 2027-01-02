#pragma once

#include "engine/amp/ShelvingToneStack.h"
#include "engine/amp/ToneStack.h"

#include <cstddef>

namespace valtor::engine {

/// The tone networks to choose from. The order is saved in presets and never changes.
enum class ToneStackKind { american, british, shelving };
inline constexpr std::size_t numToneStackKinds = 3;

/// The tone network of an amp with the bass, mid and treble knobs, for one channel.
class ToneControls {
public:
    explicit ToneControls(ToneStackKind stackKind) noexcept;

    /// Call setKnobs afterwards.
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// Knob positions from 0 to 1. Each network turns them into resistance in its own way.
    void setKnobs(double treble, double mid, double bass) noexcept;

    [[nodiscard]] double process(double input) noexcept {
        return kind == ToneStackKind::shelving ? shelving.process(input) : stack.process(input);
    }

private:
    ToneStackKind kind;
    ToneStack stack;
    ShelvingToneStack shelving;
};

/// How much louder a network must be made to match the American one with all knobs in
/// the middle.
[[nodiscard]] double makeUpGain(ToneStackKind kind) noexcept;

} // namespace valtor::engine
