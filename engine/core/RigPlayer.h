#pragma once

#include "engine/core/RigChain.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <atomic>
#include <memory>

namespace valtor::engine {

/// Plays a rig and replaces it without clicks or locks.
///
/// prepare() and setChain() must not run at the same time as each other.
class RigPlayer {
public:
    RigPlayer();
    ~RigPlayer();
    RigPlayer(const RigPlayer&) = delete;
    RigPlayer& operator=(const RigPlayer&) = delete;
    RigPlayer(RigPlayer&&) = delete;
    RigPlayer& operator=(RigPlayer&&) = delete;

    /// Installs the latest chain at once. Never call this while audio is running.
    void prepare(double sampleRate);

    /// Hands over a new chain of slots, all prepared with this specification. The
    /// audio thread fades out, switches and fades in again.
    void setChain(
        SlotRouting slots,
        const ProcessSpec& spec,
        std::shared_ptr<SceneSelection> sceneSelection = nullptr,
        std::shared_ptr<ModulatorBank> modulators = nullptr
    );

    /// Audio thread. Reads mono sound from the first channel and fills them all.
    void process(AudioBlock block) noexcept;

    /// Audio thread. Tells the rig where the DAW has put an automation slot,
    /// from 0 to 1. Only changes have an effect, so knobs can also be turned by hand.
    void setAutomation(int automationSlot, float position) noexcept;

    /// Audio thread. Tells the rig which scene the DAW has selected, from 0. Only
    /// changes have an effect, so scenes can also be selected by hand.
    void setScene(int scene) noexcept;

    /// Audio thread. Chooses the quality of every unit, now and in later chains.
    /// Units change over without a click, and the delay stays the same.
    void setQuality(Quality newQuality) noexcept { quality = newQuality; }

    /// Audio thread. Tells modulators the tempo, and the place in the song at the
    /// first sample of the next block.
    void setSongTime(const SongTime& time) noexcept { songTime = time; }

    /// Total delay of the latest chain.
    [[nodiscard]] int latencySamples() const noexcept;

private:
    static constexpr double fadeSeconds = 0.005;

    void applyFade(AudioBlock block) noexcept;
    void switchToPendingChain() noexcept;

    // Each chain has one owner at a time: pending belongs to whoever takes it
    // out, active to the audio thread, and retired waits to be deleted by
    // setChain(). Memory is therefore never freed on the audio thread.
    std::atomic<RigChain*> pending{nullptr};
    std::atomic<RigChain*> retired{nullptr};
    RigChain* active;

    SmoothedValue fade{1.0F, fadeSeconds};
    std::atomic<int> latency{0};
    /// Used only by the audio thread. Not a number means nothing was sent yet.
    std::array<float, numAutomationSlots> automation;
    int lastScene = -1;                // The same, and negative means nothing was sent yet.
    Quality quality = Quality::normal; // Also used only by the audio thread.
    SongTime songTime;                 // The same.
};

} // namespace valtor::engine
