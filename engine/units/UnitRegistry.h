#pragma once

#include "engine/core/Unit.h"

#include <memory>
#include <span>
#include <string_view>

namespace valtor::engine {

using UnitFactory = std::unique_ptr<Unit> (*)();

/// Every unit in Valtor. Units listed here are covered by the shared unit tests.
[[nodiscard]] std::span<const UnitFactory> allUnitFactories() noexcept;

/// Creates a unit by its id, or returns nothing if there is no such unit.
[[nodiscard]] std::unique_ptr<Unit> createUnit(std::string_view id);

/// The descriptions of every unit, in registry order.
[[nodiscard]] std::span<const UnitDescription* const> allUnitDescriptions();

} // namespace valtor::engine
