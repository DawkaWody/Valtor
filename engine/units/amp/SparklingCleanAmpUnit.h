#pragma once

#include "engine/units/amp/TubeAmpUnit.h"

namespace valtor::engine {

/// A clean American combo amp without its speaker: input tube, tone stack,
/// volume, second tube, master and push-pull power amp.
class SparklingCleanAmpUnit final : public TubeAmpUnit {
public:
    enum Parameter : int {
        volume,
        bass,
        mid,
        treble,
        presence,
        master,
        preampTube,
        toneStack,
        powerTube,
        bias,
        sag,
        transformer,
    };

    SparklingCleanAmpUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;
};

} // namespace valtor::engine
