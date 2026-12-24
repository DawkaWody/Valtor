#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/AlignmentDelay.h"

namespace valtor::tests {

/// Changes nothing, but needs time for it like a unit that looks ahead.
class LateUnit final : public engine::Unit {
public:
    explicit LateUnit(int latencyInSamples)
        : latency(latencyInSamples) {}

    [[nodiscard]] const engine::UnitDescription& description() const noexcept override {
        static constexpr engine::UnitDescription late{
            .id = "test.late",
            .name = "Late",
            .category = engine::UnitCategory::utility,
            .soundHint = "",
            .circuitHint = "",
            .tags = {},
            .parameters = {},
        };
        return late;
    }

    void prepare(const engine::ProcessSpec& spec) override {
        delay.prepare(spec.numChannels, latency);
    }

    void reset() noexcept override {}

    void setParameter(int /*index*/, float /*value*/) noexcept override {}

    void process(engine::AudioBlock block) noexcept override { delay.process(block); }

    [[nodiscard]] int latencySamples() const noexcept override { return latency; }

private:
    int latency;
    engine::AlignmentDelay delay;
};

} // namespace valtor::tests
