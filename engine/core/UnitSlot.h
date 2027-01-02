#pragma once

#include "engine/analysis/PeakMeter.h"
#include "engine/core/AudioStorage.h"
#include "engine/core/SceneSelection.h"
#include "engine/core/Unit.h"
#include "engine/dsp/AlignmentDelay.h"
#include "engine/dsp/SmoothedValue.h"
#include "engine/modulators/ModulatorBank.h"

#include <array>
#include <atomic>
#include <memory>
#include <optional>
#include <vector>

namespace valtor::engine {

/// The number of controls a DAW can move, whatever is in the rig.
inline constexpr int numAutomationSlots = 128;
inline constexpr int noAutomationSlot = -1;

/// A unit placed in a rig, with its settings in every scene and click-free bypass.
/// The bypassed sound is as late as the unit, so that parallel paths stay aligned.
/// Echoes and reverb ring out when they are switched off.
///
/// A knob or switch with an automation slot belongs to the DAW, so it is the same
/// in all scenes. The functions without a scene are about the one that plays.
///
/// Modulators move knobs around these settings but never change them. Which of them
/// moves a knob, and how far, is the same in all scenes.
///
/// Settings may be changed from any thread while audio is running.
class UnitSlot {
public:
    /// Units of a rig share their scene selection.
    explicit UnitSlot(
        std::unique_ptr<Unit> unitToOwn,
        std::shared_ptr<const SceneSelection> sceneSelection = std::make_shared<SceneSelection>()
    );

    [[nodiscard]] const UnitDescription& description() const noexcept;

    void setParameter(int index, float value) noexcept;
    [[nodiscard]] float parameter(int index) const noexcept;

    void setBypassed(bool shouldBeBypassed) noexcept;
    [[nodiscard]] bool isBypassed() const noexcept;

    /// These change one scene only, even if the DAW moves the knob or switch.
    void setParameterIn(int scene, int index, float value) noexcept;
    [[nodiscard]] float parameterIn(int scene, int index) const noexcept;
    void setBypassedIn(int scene, bool shouldBeBypassed) noexcept;
    [[nodiscard]] bool isBypassedIn(int scene) const noexcept;

    void copyScene(int source, int destination) noexcept;

    /// The position after the last knob stands for the on/off switch.
    [[nodiscard]] int switchIndex() const noexcept { return static_cast<int>(numParameters); }

    /// Lets an automation slot move a knob or the switch. All scenes then get
    /// its present value.
    void setAutomationSlot(int index, int automationSlot) noexcept;
    [[nodiscard]] int automationSlot(int index) const noexcept;

    /// Audio thread. Moves whatever this slot is assigned to, from 0 to 1.
    void applyAutomation(int automationSlot, float position) noexcept;

    /// Lets a modulator move a knob by up to this share of its travel, from -1 to 1.
    /// Nothing means that it leaves the knob alone. Switches and lists never move.
    void setModulation(int index, int modulator, std::optional<float> amount) noexcept;
    [[nodiscard]] std::optional<float> modulation(int index, int modulator) const noexcept;

    /// Audio thread. Moves the knobs to where the modulators are now.
    void applyModulators(const ModulatorValues& values) noexcept;

    /// The level after this unit.
    [[nodiscard]] PeakMeter& meter() noexcept { return peakMeter; }

    [[nodiscard]] int latencySamples() const noexcept;

    /// Never call this while audio is running through the slot.
    [[nodiscard]] bool loadFile(const std::filesystem::path& file);
    [[nodiscard]] FileProblem fileProblem() const noexcept;
    [[nodiscard]] CapturedGear capturedGear() const noexcept;

    /// Never call this while audio is running through the slot.
    void prepare(const ProcessSpec& spec);

    /// The same without preparing the unit again, which can take long. Silences what
    /// it has played and begins with the present settings.
    void restart();

    /// Audio thread. Call it before every block.
    void setQuality(Quality quality) noexcept { unit->setQuality(quality); }

    /// Audio thread.
    void process(AudioBlock block) noexcept;

private:
    [[nodiscard]] std::atomic<float>& storedParameter(int scene, int index) noexcept;
    [[nodiscard]] const std::atomic<float>& storedParameter(int scene, int index) const noexcept;
    [[nodiscard]] std::size_t modulationPosition(int index, int modulator) const noexcept;
    void setParameterInAllScenes(int index, float value) noexcept;
    void setBypassedInAllScenes(bool shouldBeBypassed) noexcept;

    void applyChangedParameters(int scene) noexcept;
    void storeDryAudio(AudioBlock block) noexcept;
    void processCuttingOff(AudioBlock block, int scene) noexcept;
    void processWithFade(AudioBlock block, int scene) noexcept;
    void processRingingOut(AudioBlock block, int scene) noexcept;
    void divideInput(AudioBlock block) noexcept;
    void stopWhenQuiet(AudioBlock echoes) noexcept;

    std::unique_ptr<Unit> unit;
    std::shared_ptr<const SceneSelection> selection;
    std::size_t numParameters;
    std::vector<std::atomic<float>> parameters; // Those of the first scene, then the next.
    std::array<std::atomic<bool>, numScenes> bypassed{};
    std::vector<std::atomic<int>> automationSlots;
    /// Those of the first knob, then the next. Not a number means no modulation.
    std::vector<std::atomic<float>> modulationAmounts;
    std::atomic<bool> hasModulation{false};
    PeakMeter peakMeter;

    // Used only by the audio thread, or while audio is stopped.
    std::vector<float> appliedParameters;
    std::vector<float> movements; // By modulators, one for each knob.
    bool isModulated = false;
    AudioStorage dryAudio;
    AlignmentDelay dryDelay;
    int numChannels = 0;
    SmoothedValue effectAmount{1.0F};
    bool hasEchoesLeft = false;
    int quietSamples = 0;
    int longestEchoGap = 0; // In samples. Zero if the unit doesn't ring out.
};

} // namespace valtor::engine
