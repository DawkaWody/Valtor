#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace valtor::engine {

/// Applies an impulse response to one channel without adding any delay.
///
/// It calculates the sum directly. For responses of a cabinet's length this is
/// cheap enough, and the load is the same for every sample, unlike with FFTs.
class Convolver {
public:
    /// Allocates, so never call it while audio is running. Also resets.
    void prepare(std::span<const float> impulseResponse);

    void reset() noexcept;

    /// Audio thread. Does nothing before prepare().
    void process(std::span<float> samples) noexcept;

private:
    /// Last coefficient first, in the same order as the samples in the history.
    std::vector<float> reversedResponse;
    /// The most recent input, ending before writePosition.
    std::vector<float> history;
    std::size_t writePosition = 0;
};

} // namespace valtor::engine
