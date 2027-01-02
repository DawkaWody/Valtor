#pragma once

#include "model/rig/RigController.h"
#include "model/variations/Variation.h"

#include <mutex>
#include <optional>

namespace valtor::model {

/// Lets the user hear a variation without losing the original.
///
/// It remembers only what differs, so the original can always be brought back, also
/// after other edits. Whatever saves the rig asks for the original here, because a
/// variation that the user hasn't kept is no part of the sound yet.
///
/// Safe to use from any thread except the audio thread, because a DAW may save a
/// project at any time.
class VariationAudition {
public:
    explicit VariationAudition(RigController& rigController)
        : rig(rigController) {}

    /// Plays a variation in place of the original or of another variation.
    void listenTo(const Variation& variation);

    /// Goes back to the original. Does nothing if it plays already.
    void stop();

    /// Makes the variation that plays the new original. The caller records it for undo.
    void keep();

    /// The scene of the variation that plays, or nothing while the original plays.
    [[nodiscard]] std::optional<int> scene() const;

    /// The rig without the variation that plays.
    [[nodiscard]] RigSnapshot original() const;

private:
    void goBack(); // Expects the mutex to be held.

    RigController& rig;
    mutable std::mutex mutex;
    std::optional<Variation> playing;
};

} // namespace valtor::model
