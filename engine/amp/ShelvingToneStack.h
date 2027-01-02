#pragma once

#include "engine/amp/LinearNetwork.h"

namespace valtor::engine {

/// A tone network whose knobs hardly affect each other, for one channel. Bass and treble
/// raise or lower everything below or above the middle, and can leave the sound flat. The
/// mid knob fills a dip.
///
/// Bass and treble are the passive circuit of E. J. James, "Simple Tone Control Circuit",
/// Wireless World, February 1949. The dip comes from a coil and a capacitor in series to
/// ground, behind another tube stage so that it doesn't load the first part.
class ShelvingToneStack {
public:
    /// Call setControls afterwards.
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// Electrical positions of the three potentiometers, 0 to 1. Bass and treble are flat
    /// at 0.1.
    void setControls(double treble, double mid, double bass) noexcept;

    [[nodiscard]] double process(double input) noexcept {
        return dip.process(shelves.process(input));
    }

private:
    LinearNetwork<4> shelves;
    LinearNetwork<2> dip;
};

} // namespace valtor::engine
