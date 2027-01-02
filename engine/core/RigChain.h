#pragma once

#include "engine/core/AudioStorage.h"
#include "engine/core/Routing.h"
#include "engine/core/UnitSlot.h"
#include "engine/dsp/AlignmentDelay.h"
#include "engine/modulators/ModulatorBank.h"

#include <array>
#include <memory>
#include <vector>

namespace valtor::engine {

/// The units of a rig and how they are connected. Rigs share the slots they have
/// in common, so units keep their sound when the order changes.
using SlotRouting = Routing<std::shared_ptr<UnitSlot>>;

/// A rig that is ready to play, with the memory its splits need.
class RigChain {
public:
    RigChain() = default;

    /// All slots must be prepared with the same specification.
    /// Without a scene selection there is only one scene, and without a bank there
    /// are no modulators.
    RigChain(
        SlotRouting preparedSlots,
        const ProcessSpec& spec,
        std::shared_ptr<SceneSelection> sceneSelection = nullptr,
        std::shared_ptr<ModulatorBank> modulatorBank = nullptr
    );

    /// Audio thread. Reads mono sound from the first channel and fills them all.
    void process(AudioBlock block, const SongTime& time = {}) noexcept;

    /// Audio thread.
    void applyAutomation(int automationSlot, float position) noexcept;

    /// Audio thread. Call it before every block.
    void setQuality(Quality quality) noexcept;

    /// Audio thread. Does nothing if the scene is empty.
    void selectScene(int scene) noexcept;

    /// The delay from input to output, along the slowest paths.
    [[nodiscard]] int latencySamples() const noexcept { return latency; }

private:
    struct SplitMemory {
        /// The first path is processed in place.
        AudioStorage secondPath;
        std::array<AlignmentDelay, numParallelPaths> alignment;
    };

    void processSection(AudioBlock block) noexcept;
    void processModulated(AudioBlock block, const SongTime& time) noexcept;
    void applyModulators(const ModulatorValues& values) noexcept;
    void processSplit(
        const Split<std::shared_ptr<UnitSlot>>& split,
        SplitMemory& memory,
        AudioBlock block,
        int inputChannels
    ) noexcept;

    SlotRouting slots;
    std::shared_ptr<SceneSelection> selection;
    std::shared_ptr<ModulatorBank> modulators;
    /// True at first, because the slots may come from a chain that was modulated.
    bool wasModulated = true;
    std::vector<SplitMemory> splitMemory; // One for each split.
    int latency = 0;
};

} // namespace valtor::engine
