#include "engine/dsp/AllpassDiffuser.h"

#include "engine/dsp/Denormals.h"

#include <algorithm>
#include <cmath>

namespace valtor::engine {

namespace {

/// Higher values diffuse more, but make the filters ring audibly.
constexpr float feedback = 0.6F;

} // namespace

void AllpassDiffuser::prepare(double sampleRate, const StageTimes& stageMs) {
    for (std::size_t i = 0; i < numStages; ++i) {
        const double samples = std::round(stageMs[i] * 0.001 * sampleRate);
        stages[i].delaySamples = std::max(1, static_cast<int>(samples));
        stages[i].line.prepare(stages[i].delaySamples);
    }
}

void AllpassDiffuser::reset() noexcept {
    for (auto& stage : stages) {
        stage.line.reset();
    }
}

float AllpassDiffuser::process(float input) noexcept {
    float value = input;
    for (auto& stage : stages) {
        const float delayed = stage.line.read(stage.delaySamples);
        const float toRemember = withoutDenormals(value + feedback * delayed);
        stage.line.push(toRemember);
        value = delayed - feedback * toRemember;
    }
    return value;
}

} // namespace valtor::engine
