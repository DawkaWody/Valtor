#include "engine/units/UnitRegistry.h"

#include "engine/units/utility/LevelUnit.h"

#include <array>

namespace valtor::engine {

namespace {

template <typename UnitType>
std::unique_ptr<Unit> makeUnit() {
    return std::make_unique<UnitType>();
}

constexpr std::array<UnitFactory, 1> factories{
    &makeUnit<LevelUnit>,
};

} // namespace

std::span<const UnitFactory> allUnitFactories() noexcept {
    return factories;
}

} // namespace valtor::engine
