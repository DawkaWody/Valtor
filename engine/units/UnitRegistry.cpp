#include "engine/units/UnitRegistry.h"

#include "engine/units/amp/CustomAmpUnit.h"
#include "engine/units/amp/ModernHighGainAmpUnit.h"
#include "engine/units/amp/NeuralCaptureUnit.h"
#include "engine/units/amp/SparklingCleanAmpUnit.h"
#include "engine/units/cabinet/OpenBackCabinetUnit.h"
#include "engine/units/delay/DigitalDelayUnit.h"
#include "engine/units/drive/CleanBoostUnit.h"
#include "engine/units/drive/HardClipDistortionUnit.h"
#include "engine/units/drive/MidPushOverdriveUnit.h"
#include "engine/units/drive/RoundFuzzUnit.h"
#include "engine/units/dynamics/NoiseGateUnit.h"
#include "engine/units/dynamics/PedalCompressorUnit.h"
#include "engine/units/eq/ParametricEqUnit.h"
#include "engine/units/modulation/AnalogChorusUnit.h"
#include "engine/units/modulation/FourStagePhaserUnit.h"
#include "engine/units/modulation/OpticalTremoloUnit.h"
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

constexpr auto factories = std::to_array<UnitFactory>({
    &makeUnit<AnalogChorusUnit>,
    &makeUnit<CleanBoostUnit>,
    &makeUnit<CustomAmpUnit>,
    &makeUnit<DigitalDelayUnit>,
    &makeUnit<FourStagePhaserUnit>,
    &makeUnit<HardClipDistortionUnit>,
    &makeUnit<LevelUnit>,
    &makeUnit<MidPushOverdriveUnit>,
    &makeUnit<ModernHighGainAmpUnit>,
    &makeUnit<NeuralCaptureUnit>,
    &makeUnit<NoiseGateUnit>,
    &makeUnit<OpenBackCabinetUnit>,
    &makeUnit<OpticalTremoloUnit>,
    &makeUnit<ParametricEqUnit>,
    &makeUnit<PedalCompressorUnit>,
    &makeUnit<RoomReverbUnit>,
    &makeUnit<RoundFuzzUnit>,
    &makeUnit<SparklingCleanAmpUnit>,
});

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
