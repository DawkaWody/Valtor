#include "standalone/practice/MetronomePlayHead.h"

namespace valtor::standalone {

void MetronomePlayHead::beforeRig(std::span<float> /*guitar*/) noexcept {
    const auto& grid = metronome.grid();
    const double samplesPerBeat = grid.samplesPerBeat();
    const double beatInBar = grid.position() / samplesPerBeat;
    if (beatInBar < lastBeatInBar) {
        barStart += grid.beatsPerBar();
    }
    lastBeatInBar = beatInBar;

    position.setBpm(60.0 * sampleRate / samplesPerBeat);
    position.setIsPlaying(metronome.isGridInUse());
    position.setPpqPosition(barStart + beatInBar);
}

} // namespace valtor::standalone
