#include "engine/units/cabinet/OpenBackCabinetUnit.h"

#include "engine/cab/ImpulseResponse.h"
#include "engine/cab/MicrophoneParameters.h"
#include "engine/cab/WavReader.h"
#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace valtor::engine {

namespace {

constexpr std::array<std::string_view, 3> tags{"clean", "combo", "open-back"};

constexpr std::array<std::string_view, 2> offOn{"Off", "On"};
constexpr std::array<std::string_view, 2> polarities{"Normal", "Inverted"};
/// In the order of MicrophoneKind.
constexpr std::array<std::string_view, 3> microphoneKinds{"Dynamic", "Ribbon", "Condenser"};

constexpr ParameterDescription choice(
    std::string_view id,
    std::string_view name,
    std::span<const std::string_view> choices,
    std::size_t defaultChoice
) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "",
        .minimum = 0.0F,
        .maximum = static_cast<float>(choices.size() - 1),
        .defaultValue = static_cast<float>(defaultChoice),
        .choices = choices,
    };
}

constexpr ParameterDescription
positionParameter(std::string_view id, std::string_view name, float defaultValue) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = defaultValue,
    };
}

constexpr ParameterDescription distanceParameter(std::string_view id, std::string_view name) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "cm",
        .minimum = 1.0F,
        .maximum = 30.0F,
        .defaultValue = defaultMicrophoneDistanceCm,
        .scale = ParameterScale::logarithmic,
    };
}

constexpr ParameterDescription levelParameter(std::string_view id, std::string_view name) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "dB",
        .minimum = -24.0F,
        .maximum = 12.0F,
        .defaultValue = 0.0F,
    };
}

constexpr ParameterDescription panParameter(std::string_view id, std::string_view name) {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "%",
        .minimum = -100.0F,
        .maximum = 100.0F,
        .defaultValue = 0.0F,
    };
}

constexpr const auto& ids1 = microphone_ids::microphones[0];
constexpr const auto& ids2 = microphone_ids::microphones[1];
/// The second microphone starts further out, where it adds something different.
constexpr float secondMicrophonePosition = 70.0F;

constexpr std::array parameters{
    ParameterDescription{
        .id = "lowCut",
        .name = "Low Cut",
        .unitOfMeasure = "Hz",
        .minimum = 20.0F,
        .maximum = 500.0F,
        .defaultValue = 20.0F,
        .scale = ParameterScale::logarithmic,
    },
    ParameterDescription{
        .id = "highCut",
        .name = "High Cut",
        .unitOfMeasure = "Hz",
        .minimum = 1000.0F,
        .maximum = 20000.0F,
        .defaultValue = 20000.0F,
        .scale = ParameterScale::logarithmic,
    },
    levelParameter("level", "Level"),
    choice(ids1.on, "Mic 1 On", offOn, 1),
    choice(ids1.kind, "Mic 1 Type", microphoneKinds, 0),
    positionParameter(ids1.position, "Mic 1 Position", defaultMicrophonePosition),
    distanceParameter(ids1.distance, "Mic 1 Distance"),
    levelParameter(ids1.level, "Mic 1 Level"),
    panParameter(ids1.pan, "Mic 1 Pan"),
    choice(ids1.polarity, "Mic 1 Polarity", polarities, 0),
    choice(ids2.on, "Mic 2 On", offOn, 0),
    choice(ids2.kind, "Mic 2 Type", microphoneKinds, 1),
    positionParameter(ids2.position, "Mic 2 Position", secondMicrophonePosition),
    distanceParameter(ids2.distance, "Mic 2 Distance"),
    levelParameter(ids2.level, "Mic 2 Level"),
    panParameter(ids2.pan, "Mic 2 Pan"),
    choice(ids2.polarity, "Mic 2 Polarity", polarities, 0),
    choice(microphone_ids::linedUp, "Line Up Mics", offOn, 0),
};

constexpr UnitDescription openBackDescription{
    .id = "cabinet.openBack1x12",
    .name = "Open-back 1x12 Cabinet",
    .category = UnitCategory::cabinet,
    .soundHint = "Airy and clear, with light bass and a sweet top end.",
    .circuitHint = "A model of one 12-inch speaker in a small open-back combo. "
                   "Can play your own impulse response instead.",
    .tags = tags,
    .parameters = parameters,
    .makesStereo = true, // The microphones can be panned.
    .fileKind = FileKind::impulseResponse,
};

constexpr double flatQ = std::numbers::sqrt2 / 2.0;

/// The model is calculated at one high rate and converted to the session's rate
/// like a user's file, so it sounds the same at every sample rate.
constexpr double modelSampleRate = 96000.0;
constexpr std::size_t modelLength = 5120;

/// The built-in cabinet: a chain of filters with our own values, chosen for the
/// well-known behaviour of such speakers. It isn't measured from any product.
/// It includes the default microphone, but not the sound from the far side of
/// the cone. That depends on the microphone's place, so MicrophonePair adds it.
std::array<BiquadCoefficients, 14> cabinetModel() {
    using Shape = BiquadCoefficients;
    constexpr double rate = modelSampleRate;
    return {
        // The cone resonates near 100 Hz. Below, sound from the open back
        // cancels the front, so bass falls faster than in a closed cabinet.
        Shape::highPass(rate, 82.0, 0.9),
        Shape::highPass(rate, 50.0, flatQ),
        Shape::peak(rate, 102.0, 1.6, 4.0),
        // Gentle dip in the low mids.
        Shape::peak(rate, 430.0, 0.8, -4.0),
        // Presence rise, where the cone becomes directional.
        Shape::peak(rate, 2700.0, 1.1, 5.0),
        Shape::peak(rate, 3700.0, 2.2, 3.0),
        // Cone breakup: narrow, uneven peaks and dips.
        Shape::peak(rate, 1250.0, 4.0, -2.0),
        Shape::peak(rate, 1750.0, 5.0, 1.5),
        Shape::peak(rate, 3150.0, 7.0, -2.0),
        Shape::peak(rate, 4500.0, 6.0, -3.0),
        Shape::peak(rate, 5900.0, 5.0, 3.0),
        // A 12-inch cone radiates little above 5 kHz: six filter orders.
        Shape::lowPass(rate, 5200.0, 0.52),
        Shape::lowPass(rate, 5200.0, flatQ),
        Shape::lowPass(rate, 5200.0, 1.93),
    };
}

float octavesAboveOneHertz(float frequency) noexcept {
    return std::log2(frequency);
}

float clampToRange(int index, float value) noexcept {
    const auto& range = parameters[static_cast<std::size_t>(index)];
    return std::clamp(value, range.minimum, range.maximum);
}

bool isSwitchedOn(float value) noexcept {
    return value >= 0.5F;
}

} // namespace

OpenBackCabinetUnit::OpenBackCabinetUnit()
    : lowCutOctaves(octavesAboveOneHertz(parameters[Parameter::lowCut].defaultValue))
    , highCutOctaves(octavesAboveOneHertz(parameters[Parameter::highCut].defaultValue)) {
    for (std::size_t i = Parameter::firstMicrophone; i < parameters.size(); ++i) {
        OpenBackCabinetUnit::setParameter(static_cast<int>(i), parameters[i].defaultValue);
    }
}

const UnitDescription& OpenBackCabinetUnit::staticDescription() noexcept {
    return openBackDescription;
}

const UnitDescription& OpenBackCabinetUnit::description() const noexcept {
    return openBackDescription;
}

OpenBackCabinetUnit::Recording OpenBackCabinetUnit::makeBuiltInRecording() {
    std::vector<float> samples(modelLength);
    std::array<Biquad, std::tuple_size_v<decltype(cabinetModel())>> filters;
    const auto shapes = cabinetModel();
    for (std::size_t i = 0; i < filters.size(); ++i) {
        filters[i].setCoefficients(shapes[i]);
    }
    for (std::size_t i = 0; i < samples.size(); ++i) {
        double sample = i == 0 ? 1.0 : 0.0;
        for (auto& filter : filters) {
            sample = filter.process(sample);
        }
        samples[i] = static_cast<float>(sample);
    }
    return {.sampleRate = modelSampleRate, .samples = std::move(samples)};
}

bool OpenBackCabinetUnit::loadFile(const std::filesystem::path& file) {
    auto audio = readWavFile(file);
    if (!audio) {
        return false;
    }
    // The session's rate isn't known yet, so any common rate tests usability.
    auto& samples = audio->channels.front();
    if (!makeImpulseResponse(samples, audio->sampleRate, sampleRate)) {
        return false;
    }
    userRecording = Recording{.sampleRate = audio->sampleRate, .samples = std::move(samples)};
    return true;
}

void OpenBackCabinetUnit::prepare(const ProcessSpec& spec) {
    sampleRate = spec.sampleRate;
    std::optional<std::vector<float>> response;
    if (userRecording) {
        response =
            makeImpulseResponse(userRecording->samples, userRecording->sampleRate, sampleRate);
    }
    hasMicrophones = !response;
    if (hasMicrophones) {
        const auto builtIn = makeBuiltInRecording();
        response = makeImpulseResponse(builtIn.samples, builtIn.sampleRate, sampleRate);
    }

    // Without any usable response the sound passes through unchanged.
    const auto playable = response.value_or(std::vector{1.0F});
    channels.assign(static_cast<std::size_t>(spec.numChannels), Channel{});
    for (auto& channel : channels) {
        channel.convolver.prepare(playable);
    }
    microphones.prepare(playable, sampleRate, spec.numChannels);
    lowCutOctaves.prepare(sampleRate);
    highCutOctaves.prepare(sampleRate);
    gain.prepare(sampleRate);
    reset();
}

void OpenBackCabinetUnit::reset() noexcept {
    lowCutOctaves.reset();
    highCutOctaves.reset();
    gain.reset();
    microphones.reset();
    sameSamples = channels.empty() ? 0 : channels[0].convolver.length();
    updateFilters();
    for (auto& channel : channels) {
        channel.convolver.reset();
        channel.lowCutFilter.reset();
        channel.highCutFilter.reset();
    }
}

void OpenBackCabinetUnit::setParameter(int index, float value) noexcept {
    switch (index) {
    case Parameter::lowCut:
        lowCutOctaves.setTarget(octavesAboveOneHertz(clampToRange(index, value)));
        break;
    case Parameter::highCut:
        highCutOctaves.setTarget(octavesAboveOneHertz(clampToRange(index, value)));
        break;
    case Parameter::level:
        gain.setTarget(decibelsToGain(clampToRange(index, value)));
        break;
    case Parameter::linedUp:
        microphones.setLinedUp(isSwitchedOn(value));
        break;
    default:
        setMicrophoneParameter(index - Parameter::firstMicrophone, value);
        break;
    }
}

/// The index counts from the first control of the first microphone.
void OpenBackCabinetUnit::setMicrophoneParameter(int index, float value) noexcept {
    if (index < 0 || index >= 2 * numMicrophoneControls) {
        return;
    }
    const auto microphone = static_cast<std::size_t>(index / numMicrophoneControls);
    const float safe = clampToRange(index + Parameter::firstMicrophone, value);
    auto& settings = microphoneSettings[microphone];
    switch (static_cast<MicrophoneControl>(index % numMicrophoneControls)) {
    case MicrophoneControl::on:
        settings.isOn = isSwitchedOn(safe);
        break;
    case MicrophoneControl::kind:
        settings.kind = static_cast<MicrophoneKind>(std::lround(safe));
        break;
    case MicrophoneControl::position:
        settings.placement.position = safe;
        break;
    case MicrophoneControl::distance:
        settings.placement.distanceCm = safe;
        break;
    case MicrophoneControl::level:
        settings.levelDb = safe;
        break;
    case MicrophoneControl::pan:
        settings.pan = safe / 100.0F;
        break;
    case MicrophoneControl::polarity:
        settings.isInverted = isSwitchedOn(safe);
        break;
    }
    microphones.setMicrophone(microphone, settings);
}

void OpenBackCabinetUnit::updateFilters() noexcept {
    const auto lowCutShape = BiquadCoefficients::highPass(
        sampleRate, std::exp2(static_cast<double>(lowCutOctaves.value())), flatQ
    );
    const auto highCutShape = BiquadCoefficients::lowPass(
        sampleRate, std::exp2(static_cast<double>(highCutOctaves.value())), flatQ
    );
    for (auto& channel : channels) {
        channel.lowCutFilter.setCoefficients(lowCutShape);
        channel.highCutFilter.setCoefficients(highCutShape);
    }
}

/// Moves the cut frequencies on by one sample. The filters are calculated anew
/// for every sample while they move, because larger steps are audible as clicks.
void OpenBackCabinetUnit::advanceFilters() noexcept {
    if (lowCutOctaves.isRamping() || highCutOctaves.isRamping()) {
        static_cast<void>(lowCutOctaves.next());
        static_cast<void>(highCutOctaves.next());
        updateFilters();
    }
}

/// Most of the unit's load. A guitar is mono until an effect makes it stereo, so
/// the second channel is often the same as the first and needs no calculation.
void OpenBackCabinetUnit::applyResponse(AudioBlock block) noexcept {
    if (block.numChannels() == 2) {
        const bool wasSame = sameSamples >= channels[0].convolver.length();
        const bool isSame = std::ranges::equal(block.channel(0), block.channel(1));
        sameSamples = isSame ? sameSamples + static_cast<std::size_t>(block.numSamples()) : 0;
        if (wasSame && isSame) {
            sameSamples = channels[0].convolver.length(); // Never overflows.
            channels[1].convolver.skip(block.channel(1));
            channels[0].convolver.process(block.channel(0));
            std::ranges::copy(block.channel(0), block.channel(1).begin());
            return;
        }
    } else {
        sameSamples = 0;
    }
    for (int i = 0; i < block.numChannels(); ++i) {
        channels[static_cast<std::size_t>(i)].convolver.process(block.channel(i));
    }
}

void OpenBackCabinetUnit::process(AudioBlock block) noexcept {
    applyResponse(block);
    if (hasMicrophones) {
        microphones.process(block);
    }
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        advanceFilters();
        const float currentGain = gain.next();
        for (int i = 0; i < block.numChannels(); ++i) {
            auto& channel = channels[static_cast<std::size_t>(i)];
            float& output = block.channel(i)[sample];
            const double filtered =
                channel.highCutFilter.process(channel.lowCutFilter.process(output));
            output = static_cast<float>(filtered) * currentGain;
        }
    }
}

} // namespace valtor::engine
