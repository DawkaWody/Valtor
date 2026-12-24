#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/SmoothedValue.h"
#include "engine/neural/CaptureFile.h"
#include "engine/neural/CapturePlayer.h"

#include <memory>
#include <vector>

namespace valtor::engine {

/// Plays a Neural Amp Modeler capture chosen by the user. Without one, the sound
/// passes through.
class NeuralCaptureUnit final : public Unit {
public:
    enum Parameter : int { inputLevel, outputLevel };

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    [[nodiscard]] bool loadFile(const std::filesystem::path& file) override;

    [[nodiscard]] FileProblem fileProblem() const noexcept override { return problem; }

    [[nodiscard]] CapturedGear capturedGear() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;
    [[nodiscard]] int latencySamples() const noexcept override;

private:
    Capture capture;
    /// One for each channel, or none without a capture.
    std::vector<std::unique_ptr<CapturePlayer>> players;
    FileProblem problem = FileProblem::none;
    /// Brings captures with a known loudness to the same level.
    float matchingGain = 1.0F;
    SmoothedValue inputGain{1.0F};
    SmoothedValue outputGain{1.0F};
};

} // namespace valtor::engine
