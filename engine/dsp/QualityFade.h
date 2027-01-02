#pragma once

#include "engine/core/Quality.h"
#include "engine/dsp/CircuitFade.h"

namespace valtor::engine {

/// Takes a unit that has one circuit for each quality from one to another.
class QualityFade : public CircuitFade<Quality> {
public:
    QualityFade() noexcept
        : CircuitFade(Quality::normal) {}
};

} // namespace valtor::engine
