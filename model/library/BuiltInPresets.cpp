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
            .name = "Warm Jazz Clean",
            .tags = {"clean", "warm", "jazz"},
            .units =
                {cleanAmp(
                     {{"volume", 3.5F},
                      {"bass", 5.5F},
                      {"mid", 7.0F},
                      {"treble", 3.0F},
                      {"presence", 1.0F}}
                 ),
                 cabinet({{"highCut", 4500.0F}, {"level", 5.0F}}),
                 room({{"size", 30.0F}, {"decay", 0.7F}, {"mix", 15.0F}})},
        },
        {
            .name = "Edge of Breakup",
            .tags = {"crunch", "blues", "warm"},
            .units =
                {gate(),
                 cleanAmp({{"volume", 6.5F}, {"mid", 6.5F}, {"master", 2.5F}}),
                 cabinet(),
                 room({{"mix", 15.0F}})},
        },
        {
            .name = "Singing Blues Lead",
            .tags = {"overdrive", "blues", "lead"},
            .units =
                {gate(),
                 overdrive({{"drive", 6.5F}, {"tone", 5.5F}, {"level", 7.5F}}),
                 cleanAmp({{"volume", 4.5F}, {"mid", 7.0F}, {"master", 4.0F}}),
                 cabinet({{"level", -1.5F}}),
                 delay({{"time", 360.0F}, {"feedback", 25.0F}, {"mix", 15.0F}}),
                 room({{"mix", 15.0F}})},
        },
        {
            .name = "Slapback Twang",
            .tags = {"clean", "bright", "country"},
            .units =
                {cleanAmp({{"volume", 4.0F}, {"bass", 4.0F}, {"treble", 6.0F}, {"master", 4.5F}}),
                 cabinet({{"level", -2.5F}}),
                 delay({{"time", 110.0F}, {"feedback", 5.0F}, {"tone", 4000.0F}, {"mix", 25.0F}}),
                 room({{"size", 20.0F}, {"decay", 0.5F}, {"mix", 12.0F}})},
        },
        {
            .name = "Wide Ambient Clean",
            .tags = {"clean", "ambient"},
            .units = {
                cleanAmp({{"volume", 3.5F}, {"treble", 4.5F}}),
                cabinet(),
                delay({{"time", 520.0F}, {"feedback", 50.0F}, {"tone", 3000.0F}, {"mix", 30.0F}}),
                room({{"size", 100.0F}, {"decay", 4.0F}, {"damping", 60.0F}, {"mix", 40.0F}})
            },
        },
    };
}

} // namespace valtor::model
