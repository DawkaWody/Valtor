#include "engine/dsp/PitchTimeStretcher.h"

#include <cassert>
#include <signalsmith-stretch/signalsmith-stretch.h>

namespace valtor::engine {

namespace {

/// Above this, pitches are moved less, which keeps voices and cymbals natural. The
/// library's documentation suggests this frequency.
constexpr float tonalityLimitHz = 8000.0F;

/// The library uses random numbers at very low speeds. They should repeat in tests.
constexpr long randomSeed = 1;

} // namespace

struct PitchTimeStretcher::Library {
    signalsmith::stretch::SignalsmithStretch<float> stretch{randomSeed};
    float tonalityLimit = 0.0F;
};

PitchTimeStretcher::PitchTimeStretcher()
    : library(std::make_unique<Library>()) {}

PitchTimeStretcher::~PitchTimeStretcher() = default;

void PitchTimeStretcher::prepare(int sampleRate) {
    constexpr bool shouldSpreadWork = true;
    library->stretch.presetDefault(2, static_cast<float>(sampleRate), shouldSpreadWork);
    library->tonalityLimit = tonalityLimitHz / static_cast<float>(sampleRate);
}

int PitchTimeStretcher::inputLatency() const noexcept {
    return library->stretch.inputLatency();
}

int PitchTimeStretcher::outputLatency() const noexcept {
    return library->stretch.outputLatency();
}

int PitchTimeStretcher::startLength() const noexcept {
    return library->stretch.seekLength();
}

void PitchTimeStretcher::reset() noexcept {
    library->stretch.reset();
}

void PitchTimeStretcher::start(Input input, double speed) noexcept {
    library->stretch.seek(input, startLength(), speed);
}

void PitchTimeStretcher::setPitch(float semitones) noexcept {
    library->stretch.setTransposeSemitones(semitones, library->tonalityLimit);
}

void PitchTimeStretcher::process(
    Input input, int numInputs, Output output, int numOutputs
) noexcept {
    assert(numInputs <= startLength() && numOutputs <= startLength());
    library->stretch.process(input, numInputs, output, numOutputs);
}

} // namespace valtor::engine
