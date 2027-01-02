#pragma once

#include "engine/units/amp/TubeAmpUnit.h"

namespace valtor::engine {

/// An amp that the user builds: every section can be chosen, and all of them fit together.
class CustomAmpUnit final : public TubeAmpUnit {
public:
    enum Parameter : int {
        gain,
        bass,
        mid,
        treble,
        presence,
        master,
        level,
        preamp,
        preampTube,
        toneStack,
        powerTube,
        bias,
        sag,
        transformer,
    };

    CustomAmpUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;
};

} // namespace valtor::engine
