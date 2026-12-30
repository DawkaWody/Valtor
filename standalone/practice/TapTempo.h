#pragma once

#include <deque>
#include <optional>

namespace valtor::standalone {

/// Finds the tempo from taps on a key.
class TapTempo {
public:
    /// Returns the tempo in whole beats per minute, or nothing for the first tap.
    /// A long pause starts again.
    [[nodiscard]] std::optional<double> tap(double timeMs);

private:
    std::deque<double> tapTimes;
};

} // namespace valtor::standalone
