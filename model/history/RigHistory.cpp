#include "model/history/RigHistory.h"

#include <utility>

namespace valtor::model {

void RigHistory::reset(RigSnapshot snapshot) {
    const std::scoped_lock lock{mutex};
    versions.clear();
    versions.push_back(std::move(snapshot));
    current = 0;
}

void RigHistory::record(RigSnapshot snapshot) {
    const std::scoped_lock lock{mutex};
    if (snapshot == versions[current]) {
        return;
    }
    versions.resize(current + 1); // A new edit replaces what could be redone.
    versions.push_back(std::move(snapshot));
    if (versions.size() > maximumLength) {
        versions.erase(versions.begin());
    }
    current = versions.size() - 1;
}

std::optional<RigSnapshot> RigHistory::undo() {
    const std::scoped_lock lock{mutex};
    if (current == 0) {
        return std::nullopt;
    }
    return versions[--current];
}

std::optional<RigSnapshot> RigHistory::redo() {
    const std::scoped_lock lock{mutex};
    if (current + 1 == versions.size()) {
        return std::nullopt;
    }
    return versions[++current];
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
