#include "engine/modulators/ModulatorBank.h"

#include "engine/dsp/Decibels.h"
#include "engine/modulators/ModulatorShapes.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <utility>

namespace valtor::engine {

namespace {

constexpr double slowestTempo = 1.0;
constexpr double fastestTempo = 2000.0;
/// So far that no song gets there, but near enough to count in whole numbers.
constexpr double furthestBeat = 1e9;

int toChoice(float value) noexcept {
    return static_cast<int>(std::lround(value));
}

} // namespace

ModulatorBank::Place& ModulatorBank::placeAt(int place) noexcept {
    // The place is part of this object, which can be changed here.
    return const_cast<Place&>(std::as_const(*this).placeAt(place));
}

const ModulatorBank::Place& ModulatorBank::placeAt(int place) const noexcept {
    assert(place >= 0 && place < numModulators);
    return places[static_cast<std::size_t>(place)];
}

float ModulatorBank::setting(const Place& place, ModulatorKind kind, int index) noexcept {
    return place.settings[static_cast<std::size_t>(kind)][static_cast<std::size_t>(index)].load(
        std::memory_order_relaxed
    );
}

void ModulatorBank::add(int place, ModulatorKind kind) noexcept {
    auto& added = placeAt(place);
    auto& settings = added.settings[static_cast<std::size_t>(kind)];
    const auto parameters = descriptionOf(kind).parameters;
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        settings[i].store(parameters[i].defaultValue, std::memory_order_relaxed);
    }
    added.kind.store(static_cast<int>(kind), std::memory_order_release);
}

void ModulatorBank::remove(int place) noexcept {
    auto& removed = placeAt(place);
    removed.kind.store(emptyPlace, std::memory_order_release);
    removed.shownValue.store(0.0F, std::memory_order_relaxed);
}

std::optional<ModulatorKind> ModulatorBank::kindAt(int place) const noexcept {
    const int kind = placeAt(place).kind.load(std::memory_order_acquire);
    return kind == emptyPlace ? std::nullopt : std::optional{static_cast<ModulatorKind>(kind)};
}

void ModulatorBank::setParameter(int place, int index, float value) noexcept {
    const auto kind = kindAt(place);
    assert(kind.has_value());
    if (!kind) {
        return;
    }
    const auto position = static_cast<std::size_t>(index);
    assert(position < descriptionOf(*kind).parameters.size());
    const auto& range = descriptionOf(*kind).parameters[position];
    placeAt(place).settings[static_cast<std::size_t>(*kind)][position].store(
        std::clamp(value, range.minimum, range.maximum), std::memory_order_relaxed
    );
}

float ModulatorBank::parameter(int place, int index) const noexcept {
    const auto kind = kindAt(place);
    assert(kind.has_value());
    return kind ? setting(placeAt(place), *kind, index) : 0.0F;
}

bool ModulatorBank::isInUse() const noexcept {
    return std::ranges::any_of(places, [](const Place& place) {
        return place.kind.load(std::memory_order_relaxed) != emptyPlace;
    });
}

ModulatorValues ModulatorBank::shownValues() const noexcept {
    ModulatorValues values{};
    std::ranges::transform(places, values.begin(), [](const Place& place) {
        return place.shownValue.load(std::memory_order_relaxed);
    });
    return values;
}

void ModulatorBank::prepare(double newSampleRate) noexcept {
    sampleRate = newSampleRate;
    beat = 0.0;
    samplesLeft = 0;
    currentValues = {};
    for (auto& place : places) {
        place.playingKind = emptyPlace; // So each starts again with its first update.
    }
}

void ModulatorBank::startBlock(const SongTime& time) noexcept {
    const double tempo =
        std::isfinite(time.beatsPerMinute) ? time.beatsPerMinute : SongTime::usualTempo;
    beatsPerSample = std::clamp(tempo, slowestTempo, fastestTempo) / (60.0 * sampleRate);
    if (time.beat && std::abs(*time.beat) < furthestBeat) {
        beat = *time.beat;
    }
}

bool ModulatorBank::updateIfDue() noexcept {
    if (samplesLeft > 0) {
        return false;
    }
    for (std::size_t i = 0; i < places.size(); ++i) {
        auto& place = places[i];
        const float value = nextValue(place, i);
        currentValues[i] = value;
        place.shownValue.store(value, std::memory_order_relaxed);
    }
    samplesLeft = updateInterval;
    return true;
}

void ModulatorBank::advance(std::span<const float> guitar) noexcept {
    const auto numSamples = static_cast<int>(guitar.size());
    assert(numSamples <= samplesLeft);
    for (auto& place : places) {
        if (place.playingKind == static_cast<int>(ModulatorKind::envelopeFollower)) {
            place.envelope.listen(guitar);
        }
    }
    samplesLeft -= numSamples;
    beat += beatsPerSample * numSamples;
}

float ModulatorBank::nextValue(Place& place, std::size_t number) noexcept {
    const int kind = place.kind.load(std::memory_order_acquire);
    if (kind != place.playingKind) {
        place.playingKind = kind;
        place.freePosition = 0.0;
        place.envelope.reset();
    }
    if (kind == emptyPlace) {
        return 0.0F;
    }
    switch (static_cast<ModulatorKind>(kind)) {
    case ModulatorKind::lfo:
        return nextLfoValue(place, number);
    case ModulatorKind::envelopeFollower:
        return nextEnvelopeValue(place);
    case ModulatorKind::stepSequencer:
        return nextSequencerValue(place);
    }
    return 0.0F;
}

double ModulatorBank::nextPosition(Place& place, bool isSynced, float rate, int length) noexcept {
    const double freePosition = place.freePosition;
    place.freePosition += rate * updateInterval / sampleRate;
    return isSynced ? beat / beatsOfLength(length) : freePosition;
}

float ModulatorBank::nextLfoValue(Place& place, std::size_t number) noexcept {
    const auto valueOf = [&place](int index) { return setting(place, ModulatorKind::lfo, index); };
    const double position = nextPosition(
        place,
        toChoice(valueOf(LfoSetting::sync)) != 0,
        valueOf(LfoSetting::rate),
        toChoice(valueOf(LfoSetting::length))
    );
    const auto shape = static_cast<LfoShape>(toChoice(valueOf(LfoSetting::shape)));
    return lfoValue(shape, position + valueOf(LfoSetting::phase) / 360.0, number);
}

float ModulatorBank::nextEnvelopeValue(Place& place) noexcept {
    const auto valueOf = [&place](int index) {
        return setting(place, ModulatorKind::envelopeFollower, index);
    };
    place.envelope.setTimes(
        sampleRate, valueOf(EnvelopeSetting::attack), valueOf(EnvelopeSetting::release)
    );
    const float gain = decibelsToGain(valueOf(EnvelopeSetting::sensitivity));
    return std::min(1.0F, gain * place.envelope.value());
}

float ModulatorBank::nextSequencerValue(Place& place) noexcept {
    const auto valueOf = [&place](int index) {
        return setting(place, ModulatorKind::stepSequencer, index);
    };
    const double position = nextPosition(
        place,
        toChoice(valueOf(SequencerSetting::sync)) != 0,
        valueOf(SequencerSetting::rate),
        toChoice(valueOf(SequencerSetting::length))
    );
    // The first choice is two steps.
    const auto numSteps = static_cast<std::size_t>(toChoice(valueOf(SequencerSetting::steps))) + 2;
    std::array<float, maximumSequencerSteps> levels{};
    for (std::size_t i = 0; i < numSteps; ++i) {
        levels[i] = valueOf(SequencerSetting::firstLevel + static_cast<int>(i)) / 100.0F;
    }
    const std::span<const float> used{levels.data(), numSteps};
    return sequencerValue(used, position, valueOf(SequencerSetting::glide) / 100.0F);
}

} // namespace valtor::engine
