#include "engine/core/RigPlayer.h"

#include <limits>
#include <utility>

namespace valtor::engine {

RigPlayer::RigPlayer()
    : active(std::make_unique<RigChain>().release()) {
    automation.fill(std::numeric_limits<float>::quiet_NaN());
}

RigPlayer::~RigPlayer() {
    delete pending.load();
    delete retired.load();
    delete active;
}

void RigPlayer::prepare(double sampleRate) {
    if (auto* chain = pending.exchange(nullptr, std::memory_order_acquire)) {
        delete active;
        active = chain;
    }
    fade.setTarget(1.0F);
    fade.prepare(sampleRate);
}

void RigPlayer::setChain(
    SlotRouting slots,
    const ProcessSpec& spec,
    std::shared_ptr<SceneSelection> sceneSelection,
    std::shared_ptr<ModulatorBank> modulators
) {
    auto next = std::make_unique<RigChain>(
        std::move(slots), spec, std::move(sceneSelection), std::move(modulators)
    );
    latency.store(next->latencySamples(), std::memory_order_relaxed);
    // A chain that was still waiting was never played, so it is ours to delete.
    delete pending.exchange(next.release(), std::memory_order_acq_rel);
    delete retired.exchange(nullptr, std::memory_order_acquire);
}

int RigPlayer::latencySamples() const noexcept {
    return latency.load(std::memory_order_relaxed);
}

void RigPlayer::setAutomation(int automationSlot, float position) noexcept {
    float& last = automation[static_cast<std::size_t>(automationSlot)];
    if (position == last) {
        return;
    }
    last = position;
    active->applyAutomation(automationSlot, position);
}

void RigPlayer::setScene(int scene) noexcept {
    if (scene != lastScene) {
        lastScene = scene;
        active->selectScene(scene);
    }
}

void RigPlayer::process(AudioBlock block) noexcept {
    const bool canSwitch = pending.load(std::memory_order_relaxed) != nullptr &&
                           retired.load(std::memory_order_relaxed) == nullptr;
    fade.setTarget(canSwitch ? 0.0F : 1.0F);

    active->setQuality(quality);
    active->process(block, songTime);
    songTime.beat.reset(); // It was the place of this block only.
    applyFade(block);

    if (canSwitch && !fade.isRamping()) {
        switchToPendingChain();
    }
}

void RigPlayer::applyFade(AudioBlock block) noexcept {
    if (!fade.isRamping() && fade.value() == 1.0F) {
        return;
    }
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const float gain = fade.next();
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            block.channel(channel)[sample] *= gain;
        }
    }
}

void RigPlayer::switchToPendingChain() noexcept {
    if (auto* chain = pending.exchange(nullptr, std::memory_order_acquire)) {
        retired.store(active, std::memory_order_release);
        active = chain;
    }
}

} // namespace valtor::engine
