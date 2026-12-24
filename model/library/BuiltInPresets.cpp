#include "model/library/BuiltInPresets.h"

#include "model/rig/DefaultRig.h"

#include <map>

namespace valtor::model {

namespace {

using Knobs = std::map<std::string, float, std::less<>>;

UnitState unit(std::string id, Knobs knobs = {}) {
    return {.unitId = std::move(id), .parameters = std::move(knobs), .file = {}};
}

UnitState gate() {
    return unit("dynamics.noiseGate");
}

UnitState overdrive(Knobs knobs) {
    return unit("drive.midPushOverdrive", std::move(knobs));
}

UnitState cleanAmp(Knobs knobs) {
    return unit("amp.sparklingClean", std::move(knobs));
}

UnitState cabinet(Knobs knobs = {}) {
    return unit("cabinet.openBack1x12", std::move(knobs));
}

UnitState delay(Knobs knobs) {
    return unit("delay.digital", std::move(knobs));
}

UnitState room(Knobs knobs) {
    return unit("reverb.room", std::move(knobs));
}

} // namespace

std::vector<Preset> builtInPresets() {
    return {
        {.name = "Clean Start", .tags = {"clean", "bright"}, .units = defaultRig().units},
        {
            .name = "Singing Blues Lead",
            .tags = {"overdrive", "blues", "lead"},
            .units = {
                gate(),
                overdrive({{"drive", 6.5F}, {"tone", 5.5F}, {"level", 7.5F}}),
                cleanAmp({{"volume", 4.5F}, {"mid", 7.0F}, {"master", 4.0F}}),
                cabinet({{"level", -1.5F}}),
                delay({{"time", 360.0F}, {"feedback", 25.0F}, {"mix", 15.0F}}),
                room({{"mix", 15.0F}})
            },
        },
    };
}

} // namespace valtor::model
