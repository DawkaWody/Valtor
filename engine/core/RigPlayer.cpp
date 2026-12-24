#include "engine/core/RigPlayer.h"

#include <algorithm>
#include <limits>

namespace valtor::engine {

RigPlayer::RigPlayer()
    : active(std::make_unique<UnitChain>().release()) {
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

void RigPlayer::setChain(UnitChain chain) {
    int total = 0;
    for (const auto& slot : chain) {
        total += slot->latencySamples();
    }
    latency.store(total, std::memory_order_relaxed);

    auto next = std::make_unique<UnitChain>(std::move(chain));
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
    for (const auto& unit : *active) {
        unit->applyAutomation(automationSlot, position);
    }
}

void RigPlayer::process(AudioBlock block) noexcept {
    const bool canSwitch = pending.load(std::memory_order_relaxed) != nullptr &&
                           retired.load(std::memory_order_relaxed) == nullptr;
    fade.setTarget(canSwitch ? 0.0F : 1.0F);

    processChain(*active, block);
    applyFade(block);

    if (canSwitch && !fade.isRamping()) {
        switchToPendingChain();
    }
}

void RigPlayer::processChain(const UnitChain& chain, AudioBlock block) noexcept {
    int activeChannels = 1;
    const auto makeStereo = [&block, &activeChannels] {
        for (int channel = activeChannels; channel < block.numChannels(); ++channel) {
            std::ranges::copy(block.channel(0), block.channel(channel).begin());
        }
        activeChannels = block.numChannels();
    };

    for (const auto& slot : chain) {
        if (slot->description().makesStereo) {
            makeStereo();
        }
        slot->process(block.firstChannels(activeChannels));
    }
    makeStereo();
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
