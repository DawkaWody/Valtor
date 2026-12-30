#include "standalone/practice/RecentAudio.h"

#include <algorithm>

namespace valtor::standalone {

void RecentAudio::prepare(int maximumFrames) {
    frames.assign(static_cast<std::size_t>(std::max(maximumFrames, 1)), StereoFrame{});
    next = 0;
}

void RecentAudio::push(engine::AudioBlock audio) noexcept {
    if (frames.empty()) {
        return;
    }
    for (std::size_t i = 0; i < static_cast<std::size_t>(audio.numSamples()); ++i) {
        frames[next] = frameAt(audio, i);
        next = next + 1 == frames.size() ? 0 : next + 1;
    }
}

StereoFrame RecentAudio::framesAgo(int age) const noexcept {
    if (age < 1 || age > static_cast<int>(frames.size())) {
        return {};
    }
    const auto distance = static_cast<std::size_t>(age);
    return frames[next >= distance ? next - distance : next + frames.size() - distance];
}

} // namespace valtor::standalone
