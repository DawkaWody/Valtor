#include "model/rig/DefaultRig.h"

namespace valtor::model {

namespace {

UnitState unit(std::string id, bool isBypassed = false) {
    return {.unitId = std::move(id), .isBypassed = isBypassed, .parameters = {}, .file = {}};
}

} // namespace

RigState defaultRig() {
    constexpr bool startsOff = true;
    return {
        .units = {
            unit("dynamics.noiseGate", startsOff),
            unit("drive.midPushOverdrive", startsOff),
            unit("amp.sparklingClean"),
            unit("cabinet.openBack1x12"),
            unit("eq.parametric", startsOff),
            unit("delay.digital", startsOff),
            unit("reverb.room"),
        },
    };
}

} // namespace valtor::model
