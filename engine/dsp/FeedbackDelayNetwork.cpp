#include "engine/dsp/FeedbackDelayNetwork.h"

#include "engine/dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr int updateInterval = 32;

/// Line lengths at full size. They share no simple ratios, so that their echoes
/// rarely coincide. Even lines belong to the left side, odd ones to the right.
constexpr std::array lineMs{29.9, 35.3, 41.9, 47.3, 53.7, 59.3, 66.1, 74.7};

/// Slow, slightly different movements blur the resonances that would sound
/// metallic. They are too small to be heard as detuning.
constexpr std::array modulationHz{0.31F, 0.67F, 0.43F, 0.79F, 0.53F, 0.37F, 0.71F, 0.47F};
constexpr double modulationDepthMs = 0.12;

/// The frequency at which the treble decay time applies.
constexpr double trebleFrequency = 6000.0;

/// How much of a sound is left after some time, for a given decay time.
double gainAfter(double seconds, double decaySeconds) noexcept {
    return std::pow(10.0, -3.0 * seconds / decaySeconds);
}

/// The feedback p of the filter (1 - p) / (1 - p / z) that has a gain of 1 at 0 Hz and
/// the given gain at the given angle. Solves |H|^2 = gain^2 for p.
double dampingFor(double gain, double angle) noexcept {
    const double square = gain * gain;
    const double a = 1.0 - square;
    const double b = 1.0 - square * std::cos(angle);
    return a < 1e-9 ? 0.0 : (b - std::sqrt(b * b - a * a)) / a;
}

/// Multiplies by a Hadamard matrix, scaled so that the energy stays the same.
/// Every line then feeds all the others equally.
void mixLines(std::array<float, 8>& values) noexcept {
    for (std::size_t distance = 1; distance < values.size(); distance *= 2) {
        for (std::size_t i = 0; i < values.size(); ++i) {
            if ((i & distance) == 0) {
                const float first = values[i];
                const float second = values[i + distance];
                values[i] = first + second;
                values[i + distance] = first - second;
            }
        }
    }
    constexpr float scale = 0.5F / std::numbers::sqrt2_v<float>;
    for (float& value : values) {
        value *= scale;
    }
}

} // namespace

void FeedbackDelayNetwork::Ramp::moveTo(float target) noexcept {
    step = (target - value) / static_cast<float>(updateInterval);
}

void FeedbackDelayNetwork::prepare(double newSampleRate) {
    sampleRate = newSampleRate;
    modulationDepth = static_cast<float>(modulationDepthMs * 0.001 * sampleRate);
    // Room for the modulation and the neighbours used between samples.
    const int margin = static_cast<int>(std::ceil(2.0F * modulationDepth)) + 4;
    for (std::size_t i = 0; i < numLines; ++i) {
        const double longest = lineMs[i] * 0.001 * maximumSize * sampleRate;
        lines[i].memory.prepare(static_cast<int>(std::ceil(longest)) + margin);
    }
    sizeFade.prepare(sampleRate);
    logDecaySeconds.prepare(sampleRate / updateInterval);
    trebleRatio.prepare(sampleRate / updateInterval);
    reset();
}

void FeedbackDelayNetwork::reset() noexcept {
    sizeFade.reset();
    logDecaySeconds.reset();
    trebleRatio.reset();
    updateLengths();

    for (std::size_t i = 0; i < numLines; ++i) {
        lines[i].memory.reset();
        lines[i].dampingState = 0.0F;
        lines[i].modulationPhase = static_cast<float>(i) / static_cast<float>(numLines);
    }

    // Completes a whole update, so that playing starts with settled values.
    updateRamps();
    const auto finish = [](Ramp& ramp) {
        ramp.value += ramp.step * static_cast<float>(updateInterval);
        ramp.step = 0.0F;
    };
    finish(inputGain);
    for (auto& line : lines) {
        finish(line.gain);
        finish(line.damping);
        finish(line.modulation);
    }
    samplesUntilUpdate = 0;
}

void FeedbackDelayNetwork::setDecaySeconds(float seconds) noexcept {
    logDecaySeconds.setTarget(std::log(seconds));
}

void FeedbackDelayNetwork::setTrebleDecayRatio(float ratio) noexcept {
    trebleRatio.setTarget(ratio);
}

StereoSample FeedbackDelayNetwork::process(StereoSample input) noexcept {
    if (sizeFade.advance()) {
        updateLengths();
    }
    if (samplesUntilUpdate == 0) {
        updateRamps();
        samplesUntilUpdate = updateInterval;
    }
    --samplesUntilUpdate;

    LineValues values{};
    LineValues feedback{};
    for (std::size_t i = 0; i < numLines; ++i) {
        auto& line = lines[i];
        values[i] = readLine(line);
        const float decayed = line.gain.next() * values[i];
        line.dampingState =
            withoutDenormals(decayed + line.damping.next() * (line.dampingState - decayed));
        feedback[i] = line.dampingState;
    }
    mixLines(feedback);

    const float gain = inputGain.next();
    for (std::size_t i = 0; i < numLines; ++i) {
        const float side = i % 2 == 0 ? input.left : input.right;
        lines[i].memory.push(withoutDenormals(gain * side + feedback[i]));
    }

    // Different lines on each side make the tail wide, and mixed signs keep
    // the low end from adding up.
    return {
        .left = values[0] - values[2] + values[4] - values[6],
        .right = values[1] - values[3] + values[5] - values[7],
    };
}

double FeedbackDelayNetwork::effectiveLength(const Line& line) const noexcept {
    const double amount = sizeFade.amount();
    return std::lerp(
        static_cast<double>(line.previousLength), static_cast<double>(line.nextLength), amount
    );
}

float FeedbackDelayNetwork::readLine(Line& line) const noexcept {
    const float offset = line.modulation.next();
    const int whole = static_cast<int>(offset);
    const float fraction = offset - static_cast<float>(whole);
    const float next = line.memory.readBetween(line.nextLength + whole, fraction);
    if (!sizeFade.isFading()) {
        return next;
    }
    const float previous = line.memory.readBetween(line.previousLength + whole, fraction);
    return previous + sizeFade.amount() * (next - previous);
}

void FeedbackDelayNetwork::updateLengths() noexcept {
    const auto lengthOf = [this](double milliseconds, float size) {
        return static_cast<int>(std::round(milliseconds * 0.001 * size * sampleRate));
    };
    for (std::size_t i = 0; i < numLines; ++i) {
        lines[i].previousLength = lengthOf(lineMs[i], sizeFade.previous());
        lines[i].nextLength = lengthOf(lineMs[i], sizeFade.next());
    }
    needsDecayUpdate = true;
}

void FeedbackDelayNetwork::updateRamps() noexcept {
    if (logDecaySeconds.isRamping() || trebleRatio.isRamping()) {
        static_cast<void>(logDecaySeconds.next());
        static_cast<void>(trebleRatio.next());
        needsDecayUpdate = true;
    }
    if (needsDecayUpdate) {
        updateDecay();
        // The final values are due once the size has settled.
        needsDecayUpdate = sizeFade.isFading();
    } else {
        inputGain.step = 0.0F;
        for (auto& line : lines) {
            line.gain.step = 0.0F;
            line.damping.step = 0.0F;
        }
    }
    updateModulation();
}

void FeedbackDelayNetwork::updateDecay() noexcept {
    const double decaySeconds = std::exp(logDecaySeconds.value());
    const double trebleSeconds = decaySeconds * trebleRatio.value();
    const double angle = 2.0 * std::numbers::pi * std::min(trebleFrequency / sampleRate, 0.45);

    double meanSquare = 0.0;
    for (auto& line : lines) {
        // Each line loses as much per second as all the others.
        const double seconds = (effectiveLength(line) + modulationDepth) / sampleRate;
        const double gain = gainAfter(seconds, decaySeconds);
        line.gain.moveTo(static_cast<float>(gain));
        const double damping = dampingFor(gainAfter(seconds, trebleSeconds) / gain, angle);
        line.damping.moveTo(static_cast<float>(damping));
        meanSquare += gain * gain / static_cast<double>(numLines);
    }
    // Four lines add up on each side, and the feedback repeats their energy
    // 1 / (1 - g^2) times.
    inputGain.moveTo(static_cast<float>(0.5 * std::sqrt(1.0 - meanSquare)));
}

void FeedbackDelayNetwork::updateModulation() noexcept {
    const auto secondsPerUpdate = static_cast<float>(updateInterval / sampleRate);
    for (std::size_t i = 0; i < numLines; ++i) {
        auto& line = lines[i];
        line.modulationPhase += modulationHz[i] * secondsPerUpdate;
        line.modulationPhase -= std::floor(line.modulationPhase);
        const float wave = std::sin(2.0F * std::numbers::pi_v<float> * line.modulationPhase);
        line.modulation.moveTo(modulationDepth * (1.0F + wave));
    }
}

} // namespace valtor::engine
