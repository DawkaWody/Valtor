#include "standalone/practice/StartCue.h"

#include <algorithm>

namespace valtor::standalone {

void StartCue::setCountInBars(int bars) noexcept {
    rule = std::clamp(bars, 0, maximumCountInBars);
}

void StartCue::prepare(double sampleRate) {
    detector.prepare(sampleRate);
    cancel();
}

void StartCue::arm() noexcept {
    const int chosen = rule;
    if (chosen == firstNote) {
        detector.startListening();
        state = State::waitsForNote;
    } else if (chosen > 0) {
        beginCountIn(chosen);
    } else {
        state = State::startsNow;
    }
}

void StartCue::cancel() noexcept {
    state = State::idle;
    shownBeatsLeft = 0;
}

void StartCue::beginCountIn(int bars) noexcept {
    state = State::countsIn;
    if (!metronome.isGridInUse()) {
        metronome.setGridPosition(0, 0);
    }
    // The bar line that begins the count-in comes on top. Someone who pressed the
    // key a moment too late for a line doesn't have to wait for the next one.
    const int position = metronome.grid().position();
    const bool isJustAfterLine = position > 0 && position < metronome.grid().samplesPerBeat() / 4;
    barLinesLeft = isJustAfterLine ? bars : bars + 1;
}

std::optional<int> StartCue::findStart(std::span<const float> guitar) noexcept {
    const auto note = detector.findNote(guitar);
    switch (state) {
    case State::idle:
        return std::nullopt;
    case State::startsNow:
        cancel();
        return 0;
    case State::waitsForNote:
        if (note) {
            cancel();
        }
        return note;
    case State::countsIn:
        return countIn(static_cast<int>(guitar.size()));
    }
    return std::nullopt;
}

std::optional<int> StartCue::countIn(int numSamples) noexcept {
    const auto& grid = metronome.grid();
    for (int line = grid.samplesToNextBar(); line < numSamples; line += grid.samplesPerBar()) {
        if (--barLinesLeft == 0) {
            metronome.clickBefore(line);
            cancel();
            return line;
        }
    }
    metronome.clickBefore(numSamples);
    shownBeatsLeft = barLinesLeft * grid.beatsPerBar() - grid.currentBeat();
    return std::nullopt;
}

} // namespace valtor::standalone
