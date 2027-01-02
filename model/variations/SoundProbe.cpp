#include "model/variations/SoundProbe.h"

#include "engine/core/AudioStorage.h"
#include "engine/dsp/Decibels.h"
#include "model/variations/Variation.h"

#include <algorithm>

namespace valtor::model {

namespace {

constexpr int blockSize = 256;
constexpr int numChannels = 2;

} // namespace

SoundProbe::SoundProbe(const RigSnapshot& snapshot, float inputLevelDb)
    : scene(snapshot.scenes.selected) {
    const float gain = engine::decibelsToGain(inputLevelDb);
    for (float& sample : riff.samples) {
        sample *= gain;
    }
    rig.restoreSnapshot(snapshot);
    rig.prepare({
        .sampleRate = TestRiff::sampleRate,
        .maximumBlockSize = blockSize,
        .numChannels = numChannels,
    });
    // Twice as fast, and both sounds of a comparison are played with it.
    player.setQuality(engine::Quality::eco);
}

SoundPrint SoundProbe::listenWith(const std::vector<ControlChange>& changes) {
    rig.applyChanges(scene, changes);
    auto print = listen();
    rig.applyChanges(scene, reversed(changes));
    return print;
}

SoundPrint SoundProbe::listen() {
    rig.restart();
    engine::AudioStorage storage;
    storage.prepare(numChannels, blockSize);
    SoundMeasurement measurement{riff};
    for (std::size_t start = 0; start < riff.samples.size();) {
        const auto length = std::min<std::size_t>(blockSize, riff.samples.size() - start);
        const auto block = storage.block(numChannels, static_cast<int>(length));
        std::copy_n(&riff.samples[start], length, block.channel(0).begin());
        player.process(block);
        measurement.add(block);
        start += length;
    }
    return measurement.result();
}

} // namespace valtor::model
