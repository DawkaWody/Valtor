#include "engine/core/RigChain.h"

#include <algorithm>
#include <functional>
#include <utility>

namespace valtor::engine {

namespace {

using Series = std::vector<std::shared_ptr<UnitSlot>>;

int latencyOf(const Series& series) noexcept {
    int total = 0;
    for (const auto& slot : series) {
        total += slot->latencySamples();
    }
    return total;
}

void copyFirstChannelTo(AudioBlock block, int firstChannel) noexcept {
    for (int channel = firstChannel; channel < block.numChannels(); ++channel) {
        std::ranges::copy(block.channel(0), block.channel(channel).begin());
    }
}

/// Plays a slot on the channels in use, which become all of them if it makes stereo.
void processSlot(UnitSlot& slot, AudioBlock block, int& activeChannels) noexcept {
    if (slot.description().makesStereo) {
        copyFirstChannelTo(block, activeChannels);
        activeChannels = block.numChannels();
    }
    slot.process(block.firstChannels(activeChannels));
}

void processSeries(const Series& series, AudioBlock block, int& activeChannels) noexcept {
    for (const auto& slot : series) {
        processSlot(*slot, block, activeChannels);
    }
}

/// Leaves sound in every channel, because the mix makes stereo.
void processPath(
    const ParallelPath<std::shared_ptr<UnitSlot>>& path, AudioBlock block, int activeChannels
) noexcept {
    processSeries(path.units, block, activeChannels);
    processSlot(*path.mix, block, activeChannels);
}

} // namespace

RigChain::RigChain(
    SlotRouting preparedSlots,
    const ProcessSpec& spec,
    std::shared_ptr<SceneSelection> sceneSelection,
    std::shared_ptr<ModulatorBank> modulatorBank
)
    : slots(std::move(preparedSlots))
    , selection(std::move(sceneSelection))
    , modulators(std::move(modulatorBank))
    , splitMemory(slots.splits.size())
    , latency(latencyOf(slots.start)) {
    for (std::size_t i = 0; i < slots.splits.size(); ++i) {
        const auto& split = slots.splits[i];
        auto& memory = splitMemory[i];
        memory.secondPath.prepare(spec.numChannels, spec.maximumBlockSize);

        std::array<int, numParallelPaths> latencies{};
        std::ranges::transform(split.paths, latencies.begin(), [](const auto& path) {
            return latencyOf(path.units) + path.mix->latencySamples();
        });
        const int slowest = std::ranges::max(latencies);
        for (std::size_t path = 0; path < latencies.size(); ++path) {
            memory.alignment[path].prepare(spec.numChannels, slowest - latencies[path]);
        }
        latency += slowest + latencyOf(split.after);
    }
}

void RigChain::process(AudioBlock block, const SongTime& time) noexcept {
    if (modulators != nullptr && modulators->isInUse()) {
        processModulated(block, time);
        wasModulated = true;
        return;
    }
    if (wasModulated) {
        applyModulators({}); // Puts every knob back to where it was set.
        wasModulated = false;
    }
    processSection(block);
}

/// Plays in short sections, so that knobs move often enough whatever the block size.
void RigChain::processModulated(AudioBlock block, const SongTime& time) noexcept {
    modulators->startBlock(time);
    int start = 0;
    while (start < block.numSamples()) {
        if (modulators->updateIfDue()) {
            applyModulators(modulators->values());
        }
        const int length = std::min(modulators->samplesUntilUpdate(), block.numSamples() - start);
        const auto section = block.section(start, length);
        modulators->advance(section.channel(0));
        processSection(section);
        start += length;
    }
}

void RigChain::applyModulators(const ModulatorValues& values) noexcept {
    forEachUnit(slots, [&values](const auto& slot) { slot->applyModulators(values); });
}

void RigChain::processSection(AudioBlock block) noexcept {
    int activeChannels = 1;
    processSeries(slots.start, block, activeChannels);
    for (std::size_t i = 0; i < slots.splits.size(); ++i) {
        processSplit(slots.splits[i], splitMemory[i], block, activeChannels);
        activeChannels = block.numChannels();
        processSeries(slots.splits[i].after, block, activeChannels);
    }
    copyFirstChannelTo(block, activeChannels);
}

void RigChain::processSplit(
    const Split<std::shared_ptr<UnitSlot>>& split,
    SplitMemory& memory,
    AudioBlock block,
    int inputChannels
) noexcept {
    const auto second = memory.secondPath.block(block.numChannels(), block.numSamples());
    for (int channel = 0; channel < inputChannels; ++channel) {
        std::ranges::copy(block.channel(channel), second.channel(channel).begin());
    }

    processPath(split.paths[0], block, inputChannels);
    processPath(split.paths[1], second, inputChannels);
    memory.alignment[0].process(block);
    memory.alignment[1].process(second);

    for (int channel = 0; channel < block.numChannels(); ++channel) {
        const auto output = block.channel(channel);
        std::ranges::transform(output, second.channel(channel), output.begin(), std::plus<>{});
    }
}

void RigChain::selectScene(int scene) noexcept {
    if (selection != nullptr) {
        selection->select(scene);
    }
}

void RigChain::setQuality(Quality quality) noexcept {
    forEachUnit(slots, [quality](const auto& slot) { slot->setQuality(quality); });
}

void RigChain::applyAutomation(int automationSlot, float position) noexcept {
    forEachUnit(slots, [automationSlot, position](const auto& slot) {
        slot->applyAutomation(automationSlot, position);
    });
}

} // namespace valtor::engine
