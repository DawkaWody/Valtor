#include "standalone/practice/LoopMemory.h"

#include <algorithm>

namespace valtor::standalone {

namespace {

/// How much faster than playing a loop is copied. A minute takes about a second.
constexpr int copySpeed = 64;
/// Keeps the copy well ahead even when blocks are tiny.
constexpr int minimumCopy = 1024;

} // namespace

void LoopMemory::prepare(int maximumFrames) {
    const auto size = static_cast<std::size_t>(std::max(maximumFrames, 1));
    if (versions[0].size() == size) {
        return;
    }
    for (auto& version : versions) {
        version.assign(size, StereoFrame{});
        version.shrink_to_fit();
    }
    begin();
}

void LoopMemory::begin() noexcept {
    base = 0;
    loopLength = 0;
    isLayered = false;
    copyStart = 0;
    copiedLength = 0;
}

void LoopMemory::append(const StereoFrame& frame) noexcept {
    if (loopLength < capacity()) {
        versions[base][static_cast<std::size_t>(loopLength++)] = frame;
    }
}

void LoopMemory::finish(int finalLength, std::span<const StereoFrame> beforeStart) noexcept {
    loopLength = std::clamp(finalLength, 0, loopLength);
    const auto fade = std::min(beforeStart.size(), static_cast<std::size_t>(loopLength / 2));
    const auto fadeStart = static_cast<std::size_t>(loopLength) - fade;
    const auto leadIn = beforeStart.last(fade);
    for (std::size_t i = 0; i < fade; ++i) {
        auto& frame = versions[base][fadeStart + i];
        const float amount = static_cast<float>(i + 1) / static_cast<float>(fade);
        frame = blend(frame, leadIn[i], amount);
    }
}

StereoFrame LoopMemory::read(int position) const noexcept {
    const auto version = isLayered && isCopied(position) ? 1 - base : base;
    return versions[version][static_cast<std::size_t>(position)];
}

StereoFrame LoopMemory::readDropped(int position) const noexcept {
    const auto version = isCopied(position) ? 1 - base : base;
    return versions[version][static_cast<std::size_t>(position)];
}

bool LoopMemory::canStartLayer(int position) const noexcept {
    return !isLayered || isCopyComplete() || isCopied(position);
}

void LoopMemory::startLayer(int position) noexcept {
    if (isLayered && !isCopyComplete()) {
        return;
    }
    if (isLayered) {
        base = 1 - base;
    }
    isLayered = true;
    copyStart = position;
    copiedLength = 0;
}

void LoopMemory::add(int position, const StereoFrame& frame) noexcept {
    if (isLayered && isCopied(position)) {
        auto& target = versions[1 - base][static_cast<std::size_t>(position)];
        target[0] += frame[0];
        target[1] += frame[1];
    }
}

void LoopMemory::copyAhead(int numSamples) noexcept {
    if (!isLayered) {
        return;
    }
    int left = std::min(copySpeed * numSamples + minimumCopy, loopLength - copiedLength);
    while (left > 0) {
        const int start = (copyStart + copiedLength) % loopLength;
        const int count = std::min(left, loopLength - start);
        std::copy_n(versions[base].begin() + start, count, versions[1 - base].begin() + start);
        copiedLength += count;
        left -= count;
    }
}

bool LoopMemory::isCopied(int position) const noexcept {
    const int distance = position - copyStart;
    return (distance < 0 ? distance + loopLength : distance) < copiedLength;
}

} // namespace valtor::standalone
