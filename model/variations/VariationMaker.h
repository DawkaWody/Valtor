#pragma once

#include "model/variations/Variation.h"

#include <cstdint>
#include <stop_token>
#include <vector>

namespace valtor::model {

struct VariationRequest {
    RigSnapshot rig;
    /// The level before the rig, which decides how much amps and pedals distort.
    float inputLevelDb = 0.0F;
    VariationLimits limits = {};
    /// The same seed, rig and limits give the same variations.
    std::uint64_t seed = 1;
    int count = 4;
};

enum class VariationProblem {
    none,
    /// Without sound, there is nothing to compare with.
    rigIsSilent,
    /// Everything is locked, switched off or moved by the DAW.
    nothingToChange,
    /// The limits are too narrow for the number that was asked for.
    foundFewer,
};

struct VariationSet {
    /// The rig that was varied.
    RigSnapshot original;
    std::vector<Variation> variations;
    VariationProblem problem = VariationProblem::none;

    /// Whether the variations still fit the rig. Scene names and what the DAW moves
    /// don't matter.
    [[nodiscard]] bool fits(const RigSnapshot& rig) const;
};

/// Suggests changes to the scene that plays. Each is checked by ear, so to speak: it
/// plays a riff through a copy of the rig and keeps only variations that are about as
/// loud as the original and differ from it and from each other.
///
/// Takes up to a few seconds for a heavy rig, so call it on a thread of its own. When
/// asked to stop, it soon returns what it has.
[[nodiscard]] VariationSet
makeVariations(const VariationRequest& request, const std::stop_token& stop = {});

} // namespace valtor::model
