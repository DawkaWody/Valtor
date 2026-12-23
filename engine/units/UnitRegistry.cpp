#include "engine/units/UnitRegistry.h"

#include "engine/units/delay/DigitalDelayUnit.h"
#include "engine/units/dynamics/NoiseGateUnit.h"
#include "engine/units/eq/ParametricEqUnit.h"
#include "engine/units/reverb/RoomReverbUnit.h"
#include "engine/units/utility/LevelUnit.h"

#include <array>
#include <vector>

namespace valtor::engine {

namespace {

template <typename UnitType>
std::unique_ptr<Unit> makeUnit() {
    return std::make_unique<UnitType>();
}

constexpr std::array<UnitFactory, 5> factories{
    &makeUnit<DigitalDelayUnit>,
    &makeUnit<LevelUnit>,
    &makeUnit<NoiseGateUnit>,
    &makeUnit<ParametricEqUnit>,
    &makeUnit<RoomReverbUnit>,
};

} // namespace

std::span<const UnitFactory> allUnitFactories() noexcept {
    return factories;
}

std::span<const UnitDescription* const> allUnitDescriptions() {
    static const auto descriptions = [] {
        std::vector<const UnitDescription*> result;
        result.reserve(factories.size());
        for (const auto factory : factories) {
            result.push_back(&factory()->description());
        }
        return result;
    }();
    return descriptions;
}

std::unique_ptr<Unit> createUnit(std::string_view id) {
    const auto descriptions = allUnitDescriptions();
    for (std::size_t i = 0; i < descriptions.size(); ++i) {
        if (descriptions[i]->id == id) {
            return factories[i]();
        }
    }
    return nullptr;
}

} // namespace valtor::engine
