#pragma once

#include <cstddef>
#include <vector>

namespace valtor::engine {

/// Remembers the most recent samples of one channel.
///
/// Read before pushing: a delay of 1 is then the sample pushed last.
class DelayLine {
public:
    /// Allocates memory for delays up to the given length. Also resets.
    void prepare(int maximumDelaySamples);

    /// Forgets all sound. Takes no time, however long the line is, so it is
    /// safe on the audio thread.
    void reset() noexcept { available = 0; }

    void push(float sample) noexcept {
        samples[writePosition] = sample;
        writePosition = (writePosition + 1) & mask;
        available = available < samples.size() ? available + 1 : available;
    }

    /// The sample pushed this many steps ago, from 1 to the maximum.
    [[nodiscard]] float read(int delaySamples) const noexcept {
        const auto delay = static_cast<std::size_t>(delaySamples);
        // Older memory holds sound from before the reset.
        return delay > available ? 0.0F : samples[(writePosition - delay) & mask];
    }

    /// Reads between samples, at delaySamples plus a fraction from 0 to 1.
    /// The delay must be from 2 to the maximum minus 2.
    [[nodiscard]] float readBetween(int delaySamples, float fraction) const noexcept;

    /// The sound this long before the sample pushed last, between samples too.
    /// Any delay from 0 to the maximum minus 4.
    [[nodiscard]] float readBeforeNewest(float delaySamples) const noexcept;

private:
    // The size is a power of two, so that positions wrap around with a mask.
    std::vector<float> samples{0.0F};
    std::size_t mask = 0;
    std::size_t writePosition = 0;
    std::size_t available = 0;
};

} // namespace valtor::engine
