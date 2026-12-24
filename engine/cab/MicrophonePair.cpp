#include "engine/cab/MicrophonePair.h"

#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

/// The greatest difference in distance that delays one microphone.
constexpr double greatestArrivalCm = 30.0;
/// Room for reading between samples.
constexpr int spareSamples = 8;

float signedGain(const MicrophoneSettings& settings) noexcept {
    if (!settings.isOn) {
        return 0.0F;
    }
    const float gain = decibelsToGain(settings.levelDb);
    return settings.isInverted ? -gain : gain;
}

/// Applies a function to each pair of numbers in two filters.
template <typename Function>
void forEachNumber(BiquadCoefficients& a, const BiquadCoefficients& b, Function function) noexcept {
    function(a.b0, b.b0);
    function(a.b1, b.b1);
    function(a.b2, b.b2);
    function(a.a1, b.a1);
    function(a.a2, b.a2);
}

} // namespace

void MicrophonePair::Mix::add(const Mix& other, double amount) noexcept {
    const auto addTo = [amount](double& value, double change) { value += amount * change; };
    // A filter halfway between two stable second-order filters is stable too.
    for (std::size_t i = 0; i < shape.filters.size(); ++i) {
        forEachNumber(shape.filters[i], other.shape.filters[i], addTo);
    }
    addTo(shape.farDelaySamples, other.shape.farDelaySamples);
    addTo(shape.farGain, other.shape.farGain);
    addTo(shape.gain, other.shape.gain);
    addTo(arrivalDelay, other.arrivalDelay);
    addTo(leftGain, other.leftGain);
    addTo(rightGain, other.rightGain);
    addTo(centreGain, other.centreGain);
}

MicrophonePair::Microphone::Microphone(const MicrophoneSettings& settings) noexcept
    : presence(characterOf(settings.kind).presenceDb, moveSeconds)
    , air(characterOf(settings.kind).airDb, moveSeconds)
    , gradientShare(characterOf(settings.kind).gradientShare, moveSeconds)
    , position(settings.placement.position, moveSeconds)
    , distance(settings.placement.distanceCm, moveSeconds)
    , gain(signedGain(settings), moveSeconds)
    , pan(settings.pan, moveSeconds)
    , onAmount(settings.isOn ? 1.0F : 0.0F, moveSeconds) {}

std::array<SmoothedValue*, 8> MicrophonePair::Microphone::all() noexcept {
    return {&presence, &air, &gradientShare, &position, &distance, &gain, &pan, &onAmount};
}

MicrophonePair::MicrophonePair()
    : microphones{Microphone{{}}, Microphone{{}}} {}

void MicrophonePair::prepare(
    std::span<const float> coneResponse, double newSampleRate, int numChannels
) {
    sampleRate = newSampleRate;
    model.prepare(coneResponse, sampleRate);
    const double longestSeconds =
        MicrophoneModel::maximumFarSeconds() + travelSeconds(greatestArrivalCm);
    const int longestDelay = static_cast<int>(std::ceil(longestSeconds * sampleRate));
    channels.assign(static_cast<std::size_t>(numChannels), Channel{});
    for (auto& channel : channels) {
        channel.cone.prepare(longestDelay + spareSamples);
    }
    const double stepRate = sampleRate / samplesPerStep;
    linedUpAmount.prepare(stepRate);
    for (auto& microphone : microphones) {
        for (auto* value : microphone.all()) {
            value->prepare(stepRate);
        }
    }
    reset();
}

void MicrophonePair::reset() noexcept {
    stepSamplesLeft = 0;
    linedUpAmount.reset();
    for (auto& microphone : microphones) {
        for (auto* value : microphone.all()) {
            value->reset();
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        microphones[i].current = mixFor(i);
        microphones[i].isSilent = microphones[i].gain.value() == 0.0F;
        applyFilters(i);
    }
    for (auto& channel : channels) {
        channel.cone.reset();
    }
    for (std::size_t i = 0; i < count; ++i) {
        resetFilters(i);
    }
}

void MicrophonePair::setMicrophone(std::size_t index, const MicrophoneSettings& settings) noexcept {
    auto& microphone = microphones[index];
    const auto character = characterOf(settings.kind);
    microphone.presence.setTarget(character.presenceDb);
    microphone.air.setTarget(character.airDb);
    microphone.gradientShare.setTarget(character.gradientShare);
    microphone.position.setTarget(settings.placement.position);
    microphone.distance.setTarget(settings.placement.distanceCm);
    microphone.gain.setTarget(signedGain(settings));
    microphone.pan.setTarget(settings.pan);
    microphone.onAmount.setTarget(settings.isOn ? 1.0F : 0.0F);
}

void MicrophonePair::setLinedUp(bool shouldBeLinedUp) noexcept {
    linedUpAmount.setTarget(shouldBeLinedUp ? 1.0F : 0.0F);
}

bool MicrophonePair::isMoving() noexcept {
    return linedUpAmount.isRamping() ||
           std::ranges::any_of(microphones, [](Microphone& microphone) {
               return std::ranges::any_of(microphone.all(), &SmoothedValue::isRamping);
           });
}

MicrophonePair::Mix MicrophonePair::mixFor(std::size_t index) const noexcept {
    const auto& microphone = microphones[index];
    const auto& other = microphones[1 - index];
    const float distance = microphone.distance.value();

    Mix mix;
    mix.shape = model.shapeFor(
        {
            .gradientShare = microphone.gradientShare.value(),
            .presenceDb = microphone.presence.value(),
            .airDb = microphone.air.value(),
        },
        {.position = microphone.position.value(), .distanceCm = distance}
    );
    // Only the difference between two microphones counts, so that the nearer one
    // never adds delay.
    const float extraDistance = std::max(0.0F, distance - other.distance.value());
    const float share = other.onAmount.value() * (1.0F - linedUpAmount.value());
    mix.arrivalDelay = travelSeconds(extraDistance * share) * sampleRate;

    // Equal power at every pan position, and a gain of 1 in the centre.
    const double gain = microphone.gain.value() * mix.shape.gain;
    const double angle = (1.0 + microphone.pan.value()) * std::numbers::pi / 4.0;
    mix.leftGain = gain * std::numbers::sqrt2 * std::cos(angle);
    mix.rightGain = gain * std::numbers::sqrt2 * std::sin(angle);
    mix.centreGain = gain;
    return mix;
}

void MicrophonePair::startStep() noexcept {
    static_cast<void>(linedUpAmount.next());
    for (auto& microphone : microphones) {
        for (auto* value : microphone.all()) {
            static_cast<void>(value->next());
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        auto& microphone = microphones[i];
        microphone.target = mixFor(i);
        microphone.change = microphone.target;
        microphone.change.add(microphone.current, -1.0);
        microphone.isSilent = false;
    }
    stepSamplesLeft = samplesPerStep;
}

/// Moves on by one sample.
void MicrophonePair::advance() noexcept {
    if (stepSamplesLeft == 0) {
        if (!isMoving()) {
            return;
        }
        startStep();
    }
    --stepSamplesLeft;
    for (std::size_t i = 0; i < count; ++i) {
        auto& microphone = microphones[i];
        if (stepSamplesLeft > 0) {
            microphone.current.add(microphone.change, 1.0 / samplesPerStep);
        } else {
            // Landing exactly avoids accumulated rounding errors.
            microphone.current = microphone.target;
            microphone.isSilent = microphone.gain.value() == 0.0F && !microphone.gain.isRamping();
            if (microphone.isSilent) {
                resetFilters(i); // Drops old sound before the next time it is on.
            }
        }
        applyFilters(i);
    }
}

void MicrophonePair::resetFilters(std::size_t index) noexcept {
    for (auto& channel : channels) {
        std::ranges::for_each(channel.filters[index], &Biquad::reset);
    }
}

void MicrophonePair::applyFilters(std::size_t index) noexcept {
    const auto& shapes = microphones[index].current.shape.filters;
    for (auto& channel : channels) {
        for (std::size_t i = 0; i < shapes.size(); ++i) {
            channel.filters[index][i].setCoefficients(shapes[i]);
        }
    }
}

double MicrophonePair::pickUp(std::size_t index, Channel& channel) noexcept {
    const auto& mix = microphones[index].current;
    const auto near = static_cast<float>(mix.arrivalDelay);
    const auto far = static_cast<float>(mix.arrivalDelay + mix.shape.farDelaySamples);
    double sample = channel.cone.readBeforeNewest(near) +
                    mix.shape.farGain * channel.cone.readBeforeNewest(far);
    for (auto& filter : channel.filters[index]) {
        sample = filter.process(sample);
    }
    return sample;
}

void MicrophonePair::process(AudioBlock block) noexcept {
    const bool isStereo = block.numChannels() > 1;
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        advance();
        for (int i = 0; i < block.numChannels(); ++i) {
            auto& channel = channels[static_cast<std::size_t>(i)];
            float& output = block.channel(i)[sample];
            channel.cone.push(output);
            double sum = 0.0;
            for (std::size_t index = 0; index < count; ++index) {
                const auto& microphone = microphones[index];
                if (microphone.isSilent) {
                    continue;
                }
                const double sideGain =
                    i == 0 ? microphone.current.leftGain : microphone.current.rightGain;
                const double gain = isStereo ? sideGain : microphone.current.centreGain;
                sum += gain * pickUp(index, channel);
            }
            output = static_cast<float>(sum);
        }
    }
    for (auto& channel : channels) {
        for (auto& filters : channel.filters) {
            std::ranges::for_each(filters, &Biquad::removeDenormals);
        }
    }
}

} // namespace valtor::engine
