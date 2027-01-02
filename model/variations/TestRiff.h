#pragma once

#include <cstddef>
#include <vector>

namespace valtor::model {

/// Three quarters of a second of artificial guitar for measuring a rig: three notes played
/// normally, a hard strum and its end, in which echoes can be heard.
struct TestRiff {
    static constexpr double sampleRate = 48000.0;

    std::vector<float> samples;
    /// Where the hard strum begins.
    std::size_t hardStart = 0;
    /// Where the strings are damped.
    std::size_t hardEnd = 0;
};

[[nodiscard]] TestRiff makeTestRiff();

} // namespace valtor::model
