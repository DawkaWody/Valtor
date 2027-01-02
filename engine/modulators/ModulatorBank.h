#pragma once

#include "engine/modulators/EnvelopeFollower.h"
#include "engine/modulators/ModulatorDescription.h"
#include "engine/modulators/SongTime.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <optional>
#include <span>

namespace valtor::engine {

/// Where each modulator is now, from -1 to 1. Places without one are at 0.
using ModulatorValues = std::array<float, numModulators>;

/// The modulators of a rig. It has a fixed number of places, which are empty at
/// first. How far each modulator moves which knob is known by the units.
///
/// Modulators get a new value every few samples, counted without regard to the
/// blocks of the host, so the block size doesn't change the sound.
///
/// Modulators may be added, changed and removed from any thread, but only from one
/// at a time, while audio is running.
class ModulatorBank {
public:
    /// Puts a modulator with its normal settings in a place.
    void add(int place, ModulatorKind kind) noexcept;
    void remove(int place) noexcept;

    /// Nothing if the place is empty.
    [[nodiscard]] std::optional<ModulatorKind> kindAt(int place) const noexcept;

    /// The place must have a modulator. Values are clamped.
    void setParameter(int place, int index, float value) noexcept;
    [[nodiscard]] float parameter(int place, int index) const noexcept;

    [[nodiscard]] bool isInUse() const noexcept;

    /// Where the modulators are now, for the interface.
    [[nodiscard]] ModulatorValues shownValues() const noexcept;

    /// Starts from the beginning. Never call this while audio is running.
    void prepare(double newSampleRate) noexcept;

    // The rest is for the audio thread.

    /// Call it before every block.
    void startBlock(const SongTime& time) noexcept;

    /// Calculates new values if it is time for them, and returns whether it was.
    bool updateIfDue() noexcept;

    /// Always more than zero after updateIfDue().
    [[nodiscard]] int samplesUntilUpdate() const noexcept { return samplesLeft; }

    /// Hears the guitar before the rig and moves on by as many samples, which must
    /// not be more than samplesUntilUpdate().
    void advance(std::span<const float> guitar) noexcept;

    [[nodiscard]] const ModulatorValues& values() const noexcept { return currentValues; }

private:
    static constexpr int updateInterval = 32;
    static constexpr int emptyPlace = -1;
    static constexpr std::size_t maximumSettings =
        SequencerSetting::firstLevel + maximumSequencerSteps;

    /// Each kind has settings of its own, so that none is ever read with the
    /// meaning it has for another kind.
    using Settings = std::array<std::array<std::atomic<float>, maximumSettings>, numModulatorKinds>;

    struct Place {
        std::atomic<int> kind{emptyPlace};
        Settings settings{};
        std::atomic<float> shownValue{0.0F};

        // Used only by the audio thread, or while audio is stopped.
        int playingKind = emptyPlace;
        /// Complete cycles or steps at the free rate.
        double freePosition = 0.0;
        EnvelopeFollower envelope;
    };

    [[nodiscard]] Place& placeAt(int place) noexcept;
    [[nodiscard]] const Place& placeAt(int place) const noexcept;
    [[nodiscard]] static float setting(const Place& place, ModulatorKind kind, int index) noexcept;

    [[nodiscard]] float nextValue(Place& place, std::size_t number) noexcept;
    [[nodiscard]] float nextLfoValue(Place& place, std::size_t number) noexcept;
    [[nodiscard]] float nextEnvelopeValue(Place& place) noexcept;
    [[nodiscard]] float nextSequencerValue(Place& place) noexcept;
    /// The position in cycles or steps, either at the free rate or from the tempo.
    [[nodiscard]] double nextPosition(Place& place, bool isSynced, float rate, int length) noexcept;

    std::array<Place, numModulators> places;
    double sampleRate = 48000.0;
    double beat = 0.0;
    double beatsPerSample = SongTime::usualTempo / (60.0 * 48000.0);
    int samplesLeft = 0;
    ModulatorValues currentValues{};
};

} // namespace valtor::engine
