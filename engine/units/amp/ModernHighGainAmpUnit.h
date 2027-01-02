#pragma once

#include "engine/units/amp/TubeAmpUnit.h"

namespace valtor::engine {

/// A modern high-gain amp head without its speaker: four cascaded tube stages, tone
/// stack, master and push-pull power amp with presence and depth.
class ModernHighGainAmpUnit final : public TubeAmpUnit {
public:
    enum Parameter : int {
        gain,
        bass,
        mid,
        treble,
        presence,
        depth,
        master,
        preampTube,
        toneStack,
        powerTube,
        bias,
        sag,
        transformer,
    };

    ModernHighGainAmpUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;
};

} // namespace valtor::engine
