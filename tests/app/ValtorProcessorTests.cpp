#include "model/rig/ParameterIds.h"
#include "plugin/ValtorProcessor.h"
#include "tests/support/CaptureBuilder.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::plugin::ValtorProcessor;
namespace ids = valtor::model::parameter_ids;

namespace {

constexpr int blockSize = 64;

void setLevel(ValtorProcessor& processor, const char* id, float decibels) {
    auto* parameter = processor.parameterState().getParameter(id);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(decibels));
}

float level(ValtorProcessor& processor, const char* id) {
    return processor.parameterState().getRawParameterValue(id)->load();
}

bool supports(
    const ValtorProcessor& processor,
    const juce::AudioChannelSet& input,
    const juce::AudioChannelSet& output
) {
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add(input);
    layout.outputBuses.add(output);
    return processor.isBusesLayoutSupported(layout);
}

} // namespace

TEST_CASE("ValtorProcessor passes a mono guitar to both outputs", "[app][processor]") {
    ValtorProcessor processor;
    processor.rigController().restore({});
    processor.prepareToPlay(48000.0, blockSize);
    juce::AudioBuffer<float> buffer{2, blockSize};
    buffer.clear();
    juce::FloatVectorOperations::fill(buffer.getWritePointer(0), 0.5F, blockSize);
    juce::MidiBuffer midi;

    processor.processBlock(buffer, midi);

    CHECK_THAT(buffer.getSample(0, blockSize - 1), WithinAbs(0.5, 1e-6));
    CHECK_THAT(buffer.getSample(1, blockSize - 1), WithinAbs(0.5, 1e-6));
}

TEST_CASE("ValtorProcessor uses its saved levels from the first sample", "[app][processor]") {
    ValtorProcessor processor;
    processor.rigController().restore({});
    setLevel(processor, ids::inputLevel, -20.0F);
    processor.prepareToPlay(48000.0, blockSize);
    juce::AudioBuffer<float> buffer{2, blockSize};
    juce::FloatVectorOperations::fill(buffer.getWritePointer(0), 1.0F, blockSize);
    juce::MidiBuffer midi;

    processor.processBlock(buffer, midi);

    CHECK_THAT(buffer.getSample(0, 0), WithinAbs(0.1, 1e-4));
}

TEST_CASE("ValtorProcessor reports the delay of a new capture at once", "[app][processor]") {
    const valtor::tests::TemporaryFolder folder;
    const auto file = valtor::tests::CaptureBuilder::write(
        valtor::tests::CaptureBuilder::identity(), folder.path(), "capture.nam"
    );
    ValtorProcessor processor;
    auto& rig = processor.rigController();
    rig.restore({});
    processor.prepareToPlay(44100.0, blockSize);
    const auto id = rig.addUnit("amp.neuralCapture", 0);
    REQUIRE(id.has_value());

    const int before = processor.getLatencySamples();
    REQUIRE(rig.loadFile(*id, file));
    processor.notifyRigEdited();
    const int withCapture = processor.getLatencySamples();
    rig.clearFile(*id);
    processor.notifyRigEdited();

    CHECK(before == 0);
    CHECK(withCapture > 0);
    CHECK(processor.getLatencySamples() == 0);
}

TEST_CASE("ValtorProcessor restores its state from a DAW project", "[app][processor]") {
    ValtorProcessor saved;
    setLevel(saved, ids::inputLevel, -12.0F);
    setLevel(saved, ids::outputLevel, 3.0F);
    juce::MemoryBlock data;
    saved.getStateInformation(data);

    ValtorProcessor restored;
    restored.setStateInformation(data.getData(), static_cast<int>(data.getSize()));

    CHECK_THAT(level(restored, ids::inputLevel), WithinAbs(-12.0, 0.01));
    CHECK_THAT(level(restored, ids::outputLevel), WithinAbs(3.0, 0.01));
}

TEST_CASE("ValtorProcessor restores its rig from a DAW project", "[app][processor]") {
    ValtorProcessor saved;
    saved.rigController().restore({
        {.unitId = "utility.level",
         .isBypassed = true,
         .parameters = {{"level", -6.0F}},
         .file = {}},
    });
    juce::MemoryBlock data;
    saved.getStateInformation(data);

    ValtorProcessor restored;
    restored.setStateInformation(data.getData(), static_cast<int>(data.getSize()));

    CHECK(restored.rigController().state() == saved.rigController().state());
}

TEST_CASE("ValtorProcessor keeps its sound when given damaged state", "[app][processor]") {
    ValtorProcessor processor;
    setLevel(processor, ids::inputLevel, -12.0F);
    const juce::String damaged{"{\"formatVersion\": 1, \"inputLev"};

    processor.setStateInformation(damaged.toRawUTF8(), static_cast<int>(damaged.length()));

    CHECK_THAT(level(processor, ids::inputLevel), WithinAbs(-12.0, 0.01));
}

TEST_CASE("ValtorProcessor supports mono and stereo tracks", "[app][processor]") {
    const ValtorProcessor processor;
    const auto mono = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();

    CHECK(supports(processor, mono, mono));
    CHECK(supports(processor, mono, stereo));
    CHECK(supports(processor, stereo, stereo));
    CHECK_FALSE(supports(processor, stereo, mono));
    CHECK_FALSE(supports(processor, mono, juce::AudioChannelSet::create5point1()));
}
