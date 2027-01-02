#pragma once

#include "model/rig/RigController.h"
#include "tests/support/PluckedStrings.h"
#include "tests/support/TestAudio.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace valtor::tests {

/// How loud a rig is, in dB, when a guitar is played through it.
[[nodiscard]] inline double rigLoudnessDb(const model::RigUnits& units) {
    constexpr int blockSize = 64;
    engine::RigPlayer player;
    model::RigController rig{player};
    rig.restore(units);
    rig.prepare({.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2});

    const auto& riff = pluckedStrings();
    std::vector<float> output;
    output.reserve(riff.size());
    TestAudio audio{2, blockSize};
    for (std::size_t start = 0; start + blockSize <= riff.size(); start += blockSize) {
        std::copy_n(&riff[start], blockSize, audio.channel(0).begin());
        player.process(audio.block());
        output.insert(output.end(), audio.channel(0).begin(), audio.channel(0).end());
    }
    return loudnessDb(output);
}

} // namespace valtor::tests
