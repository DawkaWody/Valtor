#pragma once

#include "engine/core/Unit.h"

#include <memory>
#include <span>

namespace valtor::engine {

using UnitFactory = std::unique_ptr<Unit> (*)();

/// Every unit in Valtor. Units listed here are covered by the shared unit tests.
[[nodiscard]] std::span<const UnitFactory> allUnitFactories() noexcept;

} // namespace valtor::engine
