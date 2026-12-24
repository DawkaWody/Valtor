#pragma once

#include "model/rig/RigState.h"

#include <cstddef>
#include <mutex>
#include <optional>
#include <vector>

namespace valtor::model {

/// Remembers earlier versions of the rig for undo and redo. Switching scenes is
/// not an edit, but undo and redo return to the scene in which the edit was made.
///
/// Safe to use from any thread except the audio thread, because a DAW may load
/// a project from its own thread.
class RigHistory {
public:
    static constexpr std::size_t maximumLength = 200;

    /// Forgets everything and starts from this rig.
    void reset(RigSnapshot snapshot);

    /// Call this after each finished edit. A rig that didn't change is ignored.
    void record(RigSnapshot snapshot);

    /// Call this when another scene plays, so that undo knows where an edit began.
    void followScene(int scene);

    /// Steps back and returns the rig to show, or nothing at the beginning.
    [[nodiscard]] std::optional<RigSnapshot> undo();

    /// Steps forward again, or returns nothing at the end.
    [[nodiscard]] std::optional<RigSnapshot> redo();

    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] bool canRedo() const;

private:
    struct Version {
        RigSnapshot rig;
        /// The scene that played before the edit that led to this version.
        int previousScene = 0;
    };

    mutable std::mutex mutex;
    std::vector<Version> versions{Version{}};
    std::size_t current = 0;
    int playingScene = 0;
};

} // namespace valtor::model
