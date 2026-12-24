#include "engine/neural/CapturePlayer.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <utility>

namespace valtor::engine {

namespace {

constexpr double dcFilterFrequency = 5.0;

} // namespace

std::unique_ptr<CapturePlayer> CapturePlayer::create(const Capture& capture) {
    auto model = NeuralModel::create(capture);
    if (model == nullptr) {
        return nullptr;
    }
    // The constructor is private.
    return std::unique_ptr<CapturePlayer>{new CapturePlayer{std::move(model), capture.sampleRate}};
}

CapturePlayer::CapturePlayer(std::unique_ptr<NeuralModel> modelToOwn, int captureRate)
    : model(std::move(modelToOwn))
    , modelRate(captureRate)
    , sampleRate(captureRate) {}

void CapturePlayer::prepare(double newSampleRate) {
    sampleRate = std::max(1, static_cast<int>(std::lround(newSampleRate)));
    dcFilter.prepare(newSampleRate, dcFilterFrequency);
    latency = 0;
    if (sampleRate != modelRate) {
        constexpr int maximumBlock = NeuralModel::maximumBlockSize;
        // Two fewer, because a chunk can begin and end with an extra sample.
        const auto chunk = std::int64_t{maximumBlock - 2} * sampleRate / modelRate;
        chunkSize = static_cast<std::size_t>(std::clamp<std::int64_t>(chunk, 1, maximumBlock));
        toModel.prepare(sampleRate, modelRate, 1);
        fromModel.prepare(modelRate, sampleRate, maximumBlock);

        // An output sample needs the model's output until some time after it, and
        // that needs the input until some time after that. Together, this is the
        // shortest delay with which every sample is ready when it is due.
        const double modelLookAhead = fromModel.lookAhead();
        latency = toModel.lookAhead() +
                  static_cast<int>(std::ceil(modelLookAhead * sampleRate / modelRate));
    }
    reset();
}

void CapturePlayer::reset() noexcept {
    model->reset();
    dcFilter.reset();
    if (sampleRate != modelRate) {
        toModel.reset(0);
        fromModel.reset(latency);
    }
}

void CapturePlayer::process(std::span<float> samples) noexcept {
    const std::size_t limit =
        sampleRate == modelRate ? std::size_t{NeuralModel::maximumBlockSize} : chunkSize;
    for (std::size_t start = 0; start < samples.size(); start += limit) {
        const auto chunk = samples.subspan(start, std::min(limit, samples.size() - start));
        if (sampleRate == modelRate) {
            model->process(chunk);
        } else {
            processConverted(chunk);
        }
        for (float& sample : chunk) {
            sample = static_cast<float>(dcFilter.process(sample));
        }
    }
}

void CapturePlayer::processConverted(std::span<float> samples) noexcept {
    std::size_t numModelSamples = 0;
    for (const float sample : samples) {
        // A damaged number would otherwise spread over the whole filter.
        toModel.push(std::isfinite(sample) ? sample : 0.0F);
        while (toModel.hasOutput()) {
            assert(numModelSamples < modelSamples.size());
            modelSamples[numModelSamples] = toModel.next();
            ++numModelSamples;
        }
    }
    const auto modelBlock = std::span{modelSamples}.first(numModelSamples);
    model->process(modelBlock);
    for (const float sample : modelBlock) {
        fromModel.push(sample);
    }
    for (float& sample : samples) {
        sample = fromModel.next();
    }
}

} // namespace valtor::engine
