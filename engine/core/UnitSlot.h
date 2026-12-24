#pragma once

#include "engine/analysis/PeakMeter.h"
#include "engine/core/AudioStorage.h"
#include "engine/core/Unit.h"
#include "engine/dsp/AlignmentDelay.h"
#include "engine/dsp/SmoothedValue.h"

#include <atomic>
#include <memory>
#include <vector>

namespace valtor::engine {

/// The number of controls a DAW can move, whatever is in the rig.
inline constexpr int numAutomationSlots = 128;
inline constexpr int noAutomationSlot = -1;

/// A unit placed in a rig, with its settings and click-free bypass. The bypassed
/// sound is as late as the unit, so that parallel paths stay aligned.
///
/// Settings may be changed from any thread while audio is running.
class UnitSlot {
public:
    explicit UnitSlot(std::unique_ptr<Unit> unitToOwn);

    [[nodiscard]] const UnitDescription& description() const noexcept;

    void setParameter(int index, float value) noexcept;
    [[nodiscard]] float parameter(int index) const noexcept;

    void setBypassed(bool shouldBeBypassed) noexcept;
    [[nodiscard]] bool isBypassed() const noexcept;

    /// The position after the last knob stands for the on/off switch.
    [[nodiscard]] int switchIndex() const noexcept { return static_cast<int>(parameters.size()); }

    /// Lets an automation slot move a knob or the switch.
    void setAutomationSlot(int index, int automationSlot) noexcept;
    [[nodiscard]] int automationSlot(int index) const noexcept;

    /// Audio thread. Moves whatever this slot is assigned to, from 0 to 1.
    void applyAutomation(int automationSlot, float position) noexcept;

    /// The level after this unit.
    [[nodiscard]] PeakMeter& meter() noexcept { return peakMeter; }

    [[nodiscard]] int latencySamples() const noexcept;

    /// Never call this while audio is running through the slot.
    [[nodiscard]] bool loadFile(const std::filesystem::path& file);
    [[nodiscard]] FileProblem fileProblem() const noexcept;
    [[nodiscard]] CapturedGear capturedGear() const noexcept;

    /// Never call this while audio is running through the slot.
    void prepare(const ProcessSpec& spec);

    /// Audio thread.
    void process(AudioBlock block) noexcept;

private:
    void applyChangedParameters() noexcept;
    void storeDryAudio(AudioBlock block) noexcept;
    void processWithFade(AudioBlock block) noexcept;

    std::unique_ptr<Unit> unit;
    std::vector<std::atomic<float>> parameters;
    std::atomic<bool> bypassed{false};
    std::vector<std::atomic<int>> automationSlots;
    PeakMeter peakMeter;

    // Used only by the audio thread, or while audio is stopped.
    std::vector<float> appliedParameters;
    AudioStorage dryAudio;
    AlignmentDelay dryDelay;
    SmoothedValue effectAmount{1.0F};
};

} // namespace valtor::engine
