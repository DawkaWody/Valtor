#include "standalone/practice/TapTempo.h"

#include "standalone/practice/TempoGrid.h"

#include <algorithm>
#include <cmath>

namespace valtor::standalone {

namespace {

constexpr double msPerMinute = 60000.0;
/// A little more than one beat of the slowest tempo.
constexpr double longestPauseMs = 1.1 * msPerMinute / TempoGrid::minimumTempo;
constexpr std::size_t maximumTaps = 9;

} // namespace

std::optional<double> TapTempo::tap(double timeMs) {
    if (!tapTimes.empty() &&
        (timeMs <= tapTimes.back() || timeMs - tapTimes.back() > longestPauseMs)) {
        tapTimes.clear();
    }
    tapTimes.push_back(timeMs);
    if (tapTimes.size() > maximumTaps) {
        tapTimes.pop_front();
    }
    if (tapTimes.size() < 2) {
        return std::nullopt;
    }
    const auto beats = static_cast<double>(tapTimes.size() - 1);
    const double tempo = std::round(msPerMinute * beats / (tapTimes.back() - tapTimes.front()));
    return std::clamp(tempo, TempoGrid::minimumTempo, TempoGrid::maximumTempo);
}

} // namespace valtor::standalone
