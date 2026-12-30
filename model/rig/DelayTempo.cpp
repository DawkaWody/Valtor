#include "model/rig/DelayTempo.h"

#include <algorithm>

namespace valtor::model {

namespace {

constexpr float msPerMinute = 60000.0F;

float beatsFor(EchoLength length) {
    switch (length) {
    case EchoLength::quarter:
        return 1.0F;
    case EchoLength::dottedEighth:
        return 0.75F;
    case EchoLength::eighth:
        return 0.5F;
    }
    return 1.0F;
}

float timeWithin(const engine::ParameterDescription& time, float wantedMs) {
    while (wantedMs > time.maximum) {
        wantedMs /= 2.0F;
    }
    return std::max(wantedMs, time.minimum);
}

} // namespace

int setDelaysToTempo(RigController& rig, double beatsPerMinute, EchoLength length) {
    if (beatsPerMinute <= 0.0) {
        return 0;
    }
    const float wantedMs = beatsFor(length) * msPerMinute / static_cast<float>(beatsPerMinute);
    int numDelays = 0;
    for (const auto& unit : rig.units()) {
        if (unit.description->category != engine::UnitCategory::delay) {
            continue;
        }
        const auto& parameters = unit.description->parameters;
        const auto time = std::ranges::find_if(parameters, [](const auto& parameter) {
            return parameter.id == "time" && parameter.unitOfMeasure == "ms";
        });
        if (time != parameters.end()) {
            const auto index = static_cast<int>(time - parameters.begin());
            rig.setParameter(unit.instanceId, index, timeWithin(*time, wantedMs));
            ++numDelays;
        }
    }
    return numDelays;
}

} // namespace valtor::model
