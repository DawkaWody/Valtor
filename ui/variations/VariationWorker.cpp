#include "ui/variations/VariationWorker.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <utility>

namespace valtor::ui {

void VariationWorker::start(model::VariationRequest request) {
    cancel();
    thread = std::jthread{[this, wanted = std::move(request)](const std::stop_token& stop) {
        const juce::ScopedNoDenormals noDenormals; // As on the audio thread.
        result = model::makeVariations(wanted, stop);
        isDone.store(true, std::memory_order_release);
    }};
}

void VariationWorker::cancel() {
    if (thread.joinable()) {
        thread.request_stop();
        thread.join(); // Takes no longer than playing the riff once.
    }
    isDone.store(false, std::memory_order_relaxed);
}

std::optional<model::VariationSet> VariationWorker::takeResult() {
    if (!isDone.load(std::memory_order_acquire)) {
        return std::nullopt;
    }
    cancel();
    return std::move(result);
}

} // namespace valtor::ui
