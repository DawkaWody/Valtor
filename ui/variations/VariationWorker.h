#pragma once

#include "model/variations/VariationMaker.h"

#include <atomic>
#include <optional>
#include <thread>

namespace valtor::ui {

/// Makes variations on a thread of its own, so that the interface never waits. All
/// functions belong to the interface thread.
class VariationWorker {
public:
    /// Begins anew. What was still being made is dropped.
    void start(model::VariationRequest request);

    void cancel();

    [[nodiscard]] bool isWorking() const { return thread.joinable(); }

    /// What was made, once after the work is done.
    [[nodiscard]] std::optional<model::VariationSet> takeResult();

private:
    /// Written by the thread before it sets isDone.
    model::VariationSet result;
    std::atomic<bool> isDone{false};
    std::jthread thread; // Last, so that it ends before the rest is destroyed.
};

} // namespace valtor::ui
