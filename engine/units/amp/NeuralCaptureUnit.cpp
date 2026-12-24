#include "engine/units/amp/NeuralCaptureUnit.h"

#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 4> tags{"capture", "nam", "amp", "pedal"};

constexpr std::array parameters{
    ParameterDescription{
        .id = "inputLevel",
        .name = "Input",
        .unitOfMeasure = "dB",
        .minimum = -24.0F,
        .maximum = 24.0F,
        .defaultValue = 0.0F,
    },
    ParameterDescription{
        .id = "outputLevel",
        .name = "Output",
        .unitOfMeasure = "dB",
        .minimum = -24.0F,
        .maximum = 24.0F,
        .defaultValue = 0.0F,
    },
};

constexpr UnitDescription neuralCaptureDescription{
    .id = "amp.neuralCapture",
    .name = "Neural Capture",
    .category = UnitCategory::amp,
    .soundHint = "Sounds like the real amp or pedal that was captured, at one fixed setting.",
    .circuitHint = "A neural network trained on recordings of real equipment. "
                   "Plays Neural Amp Modeler files (.nam).",
    .tags = tags,
    .parameters = parameters,
    .fileKind = FileKind::neuralCapture,
};

/// Brings typical captures near the level of Valtor's own amps. The Neural Amp
/// Modeler plugin aims for -18 dB, which would be a loud surprise next to them.
constexpr float targetLoudnessDb = -24.0F;

/// Quieter than this, a capture is broken.
constexpr float silentPeak = 1.0e-5F;

/// Plays a short low note to find out whether a capture makes any sound.
bool makesSound(CapturePlayer& player) {
    constexpr std::size_t numSamples = 4096;
    constexpr double noteCyclesPerSample = 110.0 / 48000.0;
    std::vector<float> note(numSamples);
    for (std::size_t i = 0; i < numSamples; ++i) {
        const double angle = 2.0 * std::numbers::pi * noteCyclesPerSample * static_cast<double>(i);
        note[i] = 0.5F * static_cast<float>(std::sin(angle));
    }
    player.process(note);
    return std::ranges::any_of(note, [](float sample) { return std::abs(sample) > silentPeak; });
}

} // namespace

const UnitDescription& NeuralCaptureUnit::staticDescription() noexcept {
    return neuralCaptureDescription;
}

const UnitDescription& NeuralCaptureUnit::description() const noexcept {
    return neuralCaptureDescription;
}

bool NeuralCaptureUnit::loadFile(const std::filesystem::path& file) {
    auto result = readCapture(file);
    if (const auto* const reason = std::get_if<FileProblem>(&result)) {
        problem = *reason;
        return false;
    }
    auto& newCapture = std::get<Capture>(result);
    auto player = CapturePlayer::create(newCapture);
    if (player != nullptr) {
        player->prepare(newCapture.sampleRate);
    }
    if (player == nullptr || !makesSound(*player)) {
        problem = FileProblem::damaged;
        return false;
    }

    problem = FileProblem::none;
    capture = std::move(newCapture);
    players.clear();
    players.push_back(std::move(player));
    matchingGain =
        capture.loudnessDb ? decibelsToGain(targetLoudnessDb - *capture.loudnessDb) : 1.0F;
    return true;
}

CapturedGear NeuralCaptureUnit::capturedGear() const noexcept {
    return capture.gear;
}

void NeuralCaptureUnit::prepare(const ProcessSpec& spec) {
    while (!players.empty() && players.size() < static_cast<std::size_t>(spec.numChannels)) {
        auto player = CapturePlayer::create(capture);
        if (player == nullptr) {
            // Only possible without enough memory, as it worked before.
            problem = FileProblem::tooDemanding;
            players.clear();
            break;
        }
        players.push_back(std::move(player));
    }
    for (const auto& player : players) {
        player->prepare(spec.sampleRate);
    }
    inputGain.prepare(spec.sampleRate);
    outputGain.prepare(spec.sampleRate);
    reset();
}

void NeuralCaptureUnit::reset() noexcept {
    for (const auto& player : players) {
        player->reset();
    }
    inputGain.reset();
    outputGain.reset();
}

void NeuralCaptureUnit::setParameter(int index, float value) noexcept {
    if (index != Parameter::inputLevel && index != Parameter::outputLevel) {
        return;
    }
    const auto& range = parameters[static_cast<std::size_t>(index)];
    const float newGain = decibelsToGain(std::clamp(value, range.minimum, range.maximum));
    (index == Parameter::inputLevel ? inputGain : outputGain).setTarget(newGain);
}

int NeuralCaptureUnit::latencySamples() const noexcept {
    return players.empty() ? 0 : players.front()->latencySamples();
}

void NeuralCaptureUnit::process(AudioBlock block) noexcept {
    const auto applyGain = [block](SmoothedValue& gain, float fixedGain) {
        for (std::size_t i = 0; i < static_cast<std::size_t>(block.numSamples()); ++i) {
            const float currentGain = gain.next() * fixedGain;
            for (int channel = 0; channel < block.numChannels(); ++channel) {
                block.channel(channel)[i] *= currentGain;
            }
        }
    };

    applyGain(inputGain, 1.0F);
    if (players.empty()) {
        applyGain(outputGain, 1.0F);
        return;
    }
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        players[static_cast<std::size_t>(channel)]->process(block.channel(channel));
    }
    applyGain(outputGain, matchingGain);
}

} // namespace valtor::engine
