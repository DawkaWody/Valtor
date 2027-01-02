#include "model/variations/VariationAudition.h"

namespace valtor::model {

void VariationAudition::listenTo(const Variation& variation) {
    const std::scoped_lock lock{mutex};
    goBack();
    rig.applyChanges(variation.scene, variation.changes);
    playing = variation;
}

void VariationAudition::stop() {
    const std::scoped_lock lock{mutex};
    goBack();
}

void VariationAudition::goBack() {
    if (playing) {
        rig.applyChanges(playing->scene, reversed(playing->changes));
        playing.reset();
    }
}

void VariationAudition::keep() {
    const std::scoped_lock lock{mutex};
    playing.reset();
}

std::optional<int> VariationAudition::scene() const {
    const std::scoped_lock lock{mutex};
    return playing ? std::optional{playing->scene} : std::nullopt;
}

RigSnapshot VariationAudition::original() const {
    const std::scoped_lock lock{mutex};
    auto snapshot = rig.snapshot();
    if (playing) {
        applyChanges(snapshot, playing->scene, reversed(playing->changes));
    }
    return snapshot;
}

} // namespace valtor::model
