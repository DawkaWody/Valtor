#pragma once

#include "engine/cab/MicrophoneModel.h"
#include "engine/core/AudioBlock.h"
#include "engine/dsp/DelayLine.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <span>
#include <vector>

namespace valtor::engine {

struct MicrophoneSettings {
    bool isOn = false;
    MicrophoneKind kind = MicrophoneKind::dynamic;
    MicrophonePlacement placement;
    float levelDb = 0.0F;
    /// From -1 for left to 1 for right.
    float pan = 0.0F;
    bool isInverted = false;
};

/// Two microphones in front of a speaker, moved while playing without clicks.
///
/// Moving a microphone changes a few filters and echoes and no impulse
/// response. So nothing has to be built on another thread and handed over,
/// automation is exact, and a DAW's faster-than-real-time export sounds the same
/// as playing.
///
/// prepare() allocates. Everything else runs on the audio thread.
class MicrophonePair {
public:
    static constexpr std::size_t count = 2;

    MicrophonePair();

    /// Needs the response of the cone without its far side. Also resets.
    void prepare(std::span<const float> coneResponse, double sampleRate, int numChannels);

    /// Forgets all sound and jumps to the latest settings.
    void reset() noexcept;

    void setMicrophone(std::size_t index, const MicrophoneSettings& settings) noexcept;

    /// Lined up microphones hear the speaker at the same moment. Otherwise the
    /// more distant one hears it later.
    void setLinedUp(bool shouldBeLinedUp) noexcept;

    /// Turns the sound of the cone into that of the microphones. With a single
    /// channel, panning does nothing.
    void process(AudioBlock block) noexcept;

private:
    /// Shapes are worked out at this interval while something moves. In between,
    /// all their numbers move in straight lines.
    static constexpr int samplesPerStep = 16;
    static constexpr double moveSeconds = 0.05;

    /// All numbers that change the sound of one microphone.
    struct Mix {
        MicrophoneShape shape;
        double arrivalDelay = 0.0;
        double leftGain = 0.0;
        double rightGain = 0.0;
        double centreGain = 0.0;

        void add(const Mix& other, double amount) noexcept;
    };

    struct Microphone {
        SmoothedValue presence;
        SmoothedValue air;
        SmoothedValue gradientShare;
        SmoothedValue position;
        SmoothedValue distance;
        /// Is negative with inverted polarity and 0 when off.
        SmoothedValue gain;
        SmoothedValue pan;
        SmoothedValue onAmount;

        explicit Microphone(const MicrophoneSettings& settings) noexcept;
        [[nodiscard]] std::array<SmoothedValue*, 8> all() noexcept;

        Mix current;
        Mix target;
        /// From one step to the next.
        Mix change;
        bool isSilent = false;
    };

    struct Channel {
        DelayLine cone;
        std::array<std::array<Biquad, 4>, count> filters;
    };

    [[nodiscard]] bool isMoving() noexcept;
    [[nodiscard]] Mix mixFor(std::size_t index) const noexcept;
    void startStep() noexcept;
    void advance() noexcept;
    void resetFilters(std::size_t index) noexcept;
    void applyFilters(std::size_t index) noexcept;
    [[nodiscard]] double pickUp(std::size_t index, Channel& channel) noexcept;

    MicrophoneModel model;
    double sampleRate = 48000.0;
    std::array<Microphone, count> microphones;
    SmoothedValue linedUpAmount{0.0F, moveSeconds};
    std::vector<Channel> channels;
    int stepSamplesLeft = 0;
};

} // namespace valtor::engine
