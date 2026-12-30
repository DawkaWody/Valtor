#include "standalone/recorder/AudioFifo.h"

#include <algorithm>

namespace valtor::standalone {

AudioFifo::AudioFifo(int numChannels, int capacity)
    : fifo(capacity)
    , samples(numChannels, capacity) {
    samples.clear();
}

bool AudioFifo::push(const float* const* channels, int numSamples) noexcept {
    if (fifo.getFreeSpace() < numSamples) {
        return false;
    }
    const auto place = fifo.write(numSamples);
    for (int channel = 0; channel < samples.getNumChannels(); ++channel) {
        const float* source = channels[channel];
        float* destination = samples.getWritePointer(channel);
        std::copy_n(source, place.blockSize1, destination + place.startIndex1);
        std::copy_n(source + place.blockSize1, place.blockSize2, destination + place.startIndex2);
    }
    return true;
}

int AudioFifo::pop(float* const* channels, int maximumSamples) noexcept {
    const auto place = fifo.read(std::min(maximumSamples, fifo.getNumReady()));
    for (int channel = 0; channel < samples.getNumChannels(); ++channel) {
        const float* source = samples.getReadPointer(channel);
        float* destination = channels[channel];
        std::copy_n(source + place.startIndex1, place.blockSize1, destination);
        std::copy_n(source + place.startIndex2, place.blockSize2, destination + place.blockSize1);
    }
    return place.blockSize1 + place.blockSize2;
}

} // namespace valtor::standalone
