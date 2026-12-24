#include "engine/dsp/Convolver.h"

#include "engine/dsp/DotProduct.h"

#include <algorithm>
#include <cassert>

namespace valtor::engine {

void Convolver::prepare(std::span<const float> impulseResponse) {
    assert(!impulseResponse.empty());
    reversedResponse.assign(impulseResponse.rbegin(), impulseResponse.rend());
    // Twice the length, so that old samples rarely need to be moved.
    history.assign(2 * reversedResponse.size(), 0.0F);
    reset();
}

void Convolver::reset() noexcept {
    std::ranges::fill(history, 0.0F);
    writePosition = reversedResponse.size();
}

void Convolver::remember(float sample) noexcept {
    if (writePosition == history.size()) {
        const auto length = reversedResponse.size();
        std::copy(
            history.end() - static_cast<std::ptrdiff_t>(length), history.end(), history.begin()
        );
        writePosition = length;
    }
    history[writePosition] = sample;
    ++writePosition;
}

void Convolver::skip(std::span<const float> samples) noexcept {
    if (reversedResponse.empty()) {
        return;
    }
    for (const float sample : samples) {
        remember(sample);
    }
}

void Convolver::process(std::span<float> samples) noexcept {
    const auto length = reversedResponse.size();
    if (length == 0) {
        return;
    }
    for (float& sample : samples) {
        remember(sample);
        const auto recent = std::span{history}.subspan(writePosition - length, length);
        sample = dotProduct(reversedResponse, recent);
    }
}

} // namespace valtor::engine
