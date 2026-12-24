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

    /// Audio thread. Takes in sound like process(), but saves the work of
    /// calculating a result that isn't needed.
    void skip(std::span<const float> samples) noexcept;

    /// Older sound than this many samples has no effect.
    [[nodiscard]] std::size_t length() const noexcept { return reversedResponse.size(); }

private:
    void remember(float sample) noexcept;

    /// Last coefficient first, in the same order as the samples in the history.
    std::vector<float> reversedResponse;
    /// The most recent input, ending before writePosition.
    std::vector<float> history;
    std::size_t writePosition = 0;
};

} // namespace valtor::engine
