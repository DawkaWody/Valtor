#include "engine/dsp/OpAmpGainStage.h"

#include <algorithm>
#include <cstddef>
#include <numbers>

namespace valtor::engine {

OpAmpGainStage::OpAmpGainStage(const OpAmpGainParts& stageParts) noexcept
    : parts(stageParts) {}

void OpAmpGainStage::prepare(double sampleRate) noexcept {
    for (std::size_t i = 0; i < paths.size(); ++i) {
        const auto& path = parts.groundPaths[i];
        paths[i].voltsPerAmpere = 1.0 / (sampleRate * path.farads);
        paths[i].conductance = 1.0 / (path.ohms + paths[i].voltsPerAmpere);
    }
    openLoopStep = 2.0 * std::numbers::pi * parts.gainBandwidthHertz / sampleRate;
    largestStep = parts.voltsPerSecond / sampleRate;
    setFeedbackOhms(1.0 / feedbackConductance);
    reset();
}

void OpAmpGainStage::reset() noexcept {
    for (auto& path : paths) {
        path.capacitorVolts = 0.0;
    }
    outputVolts = 0.0;
}

void OpAmpGainStage::setFeedbackOhms(double ohms) noexcept {
    feedbackConductance = 1.0 / ohms;
    ohmsAtInput = 1.0 / (feedbackConductance + paths[0].conductance + paths[1].conductance);
    feedbackShare = feedbackConductance * ohmsAtInput;
}

double OpAmpGainStage::process(double inputVolts) noexcept {
    // The inverting input sits at restVolts + feedbackShare * output.
    double restVolts = 0.0;
    for (const auto& path : paths) {
        restVolts += path.conductance * path.capacitorVolts * ohmsAtInput;
    }

    // The output moves in proportion to the difference between the two inputs, but
    // no faster than the op-amp can and no further than its supply allows.
    const double wantedVolts = (outputVolts + openLoopStep * (inputVolts - restVolts)) /
                               (1.0 + openLoopStep * feedbackShare);
    const double step = std::clamp(wantedVolts - outputVolts, -largestStep, largestStep);
    outputVolts = std::clamp(outputVolts + step, -parts.maximumVolts, parts.maximumVolts);

    const double invertingVolts = restVolts + feedbackShare * outputVolts;
    for (auto& path : paths) {
        const double amperes = (invertingVolts - path.capacitorVolts) * path.conductance;
        path.capacitorVolts += amperes * path.voltsPerAmpere;
    }
    return outputVolts;
}

} // namespace valtor::engine
