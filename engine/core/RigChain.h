#pragma once

#include "engine/core/AudioStorage.h"
#include "engine/core/Routing.h"
#include "engine/core/UnitSlot.h"
#include "engine/dsp/AlignmentDelay.h"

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
    /// Without a scene selection there is only one scene.
    RigChain(
        SlotRouting preparedSlots,
        const ProcessSpec& spec,
        std::shared_ptr<SceneSelection> sceneSelection = nullptr
    );

    /// Audio thread. Reads mono sound from the first channel and fills them all.
    void process(AudioBlock block) noexcept;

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

    void processSplit(
        const Split<std::shared_ptr<UnitSlot>>& split,
        SplitMemory& memory,
        AudioBlock block,
        int inputChannels
    ) noexcept;

    SlotRouting slots;
    std::shared_ptr<SceneSelection> selection;
    std::vector<SplitMemory> splitMemory; // One for each split.
    int latency = 0;
};

} // namespace valtor::engine
