#include "model/history/RigHistory.h"

#include <utility>

namespace valtor::model {

namespace {

/// Whether two versions differ at most in the scene that plays.
bool isSameRig(const RigSnapshot& first, RigSnapshot second) {
    second.scenes.selected = first.scenes.selected;
    return first == second;
}

} // namespace

void RigHistory::reset(RigSnapshot snapshot) {
    const std::scoped_lock lock{mutex};
    playingScene = snapshot.scenes.selected;
    versions.clear();
    versions.push_back({.rig = std::move(snapshot), .previousScene = playingScene});
    current = 0;
}

void RigHistory::record(RigSnapshot snapshot) {
    const std::scoped_lock lock{mutex};
    const int previousScene = std::exchange(playingScene, snapshot.scenes.selected);
    if (isSameRig(snapshot, versions[current].rig)) {
        return;
    }
    versions.resize(current + 1); // A new edit replaces what could be redone.
    versions.push_back({.rig = std::move(snapshot), .previousScene = previousScene});
    if (versions.size() > maximumLength) {
        versions.erase(versions.begin());
    }
    current = versions.size() - 1;
}

void RigHistory::followScene(int scene) {
    const std::scoped_lock lock{mutex};
    playingScene = scene;
}

std::optional<RigSnapshot> RigHistory::undo() {
    const std::scoped_lock lock{mutex};
    if (current == 0) {
        return std::nullopt;
    }
    const int previousScene = versions[current].previousScene;
    auto rig = versions[--current].rig;
    if (rig.scenes.isUsed(previousScene)) {
        rig.scenes.selected = previousScene;
    }
    playingScene = rig.scenes.selected;
    return rig;
}

std::optional<RigSnapshot> RigHistory::redo() {
    const std::scoped_lock lock{mutex};
    if (current + 1 == versions.size()) {
        return std::nullopt;
    }
    const auto& rig = versions[++current].rig;
    playingScene = rig.scenes.selected;
    return rig;
}

bool RigHistory::canUndo() const {
    const std::scoped_lock lock{mutex};
    return current > 0;
}

bool RigHistory::canRedo() const {
    const std::scoped_lock lock{mutex};
    return current + 1 < versions.size();
}

} // namespace valtor::model
