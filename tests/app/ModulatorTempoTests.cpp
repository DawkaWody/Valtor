// Modulators that follow the tempo of a DAW, of the metronome and of an exported take.

#include "plugin/ValtorProcessor.h"
#include "standalone/practice/MetronomePlayHead.h"
#include "standalone/recorder/TakeExporter.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/SoundFiles.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::engine::LfoSetting;
using valtor::engine::LfoShape;
using valtor::engine::ModulatorKind;
using valtor::plugin::ValtorProcessor;
using namespace valtor;
using namespace valtor::standalone;

namespace {

constexpr int blockSize = 64;
constexpr double sampleRate = 48000.0;

class FakeDaw final : public juce::AudioPlayHead {
public:
    [[nodiscard]] juce::Optional<PositionInfo> getPosition() const override { return position; }

    PositionInfo position;
};

/// A plugin with one ramp per beat, whose value shows the place within the beat.
struct ModulatedPlugin {
    ModulatedPlugin() {
        auto& rig = processor.rigController();
        rig.restore({{.unitId = "utility.level", .parameters = {}, .file = {}}});
        const auto lfo = rig.addModulator(ModulatorKind::lfo).value();
        rig.setModulatorParameter(lfo, LfoSetting::shape, static_cast<float>(LfoShape::rampUp));
        rig.setModulatorParameter(lfo, LfoSetting::sync, 1.0F);
        processor.prepareToPlay(sampleRate, blockSize);
    }

    ~ModulatedPlugin() { processor.setPlayHead(nullptr); }

    ModulatedPlugin(const ModulatedPlugin&) = delete;
    ModulatedPlugin& operator=(const ModulatedPlugin&) = delete;
    ModulatedPlugin(ModulatedPlugin&&) = delete;
    ModulatedPlugin& operator=(ModulatedPlugin&&) = delete;

    void play() {
        juce::AudioBuffer<float> buffer{2, blockSize};
        buffer.clear();
        juce::MidiBuffer midi;
        processor.processBlock(buffer, midi);
    }

    /// From 0 to 1, as it was up to 32 samples ago.
    [[nodiscard]] double placeInBeat() {
        return (processor.rigController().modulators().front().value + 1.0) / 2.0;
    }

    ValtorProcessor processor;
};

} // namespace

TEST_CASE("Modulators follow the position of the DAW", "[app][modulators]") {
    ModulatedPlugin plugin;
    FakeDaw daw;
    plugin.processor.setPlayHead(&daw);
    daw.position.setBpm(90.0);
    daw.position.setIsPlaying(true);

    for (const double beat : {12.25, 3.5, -0.25}) {
        daw.position.setPpqPosition(beat);
        plugin.play();
        CHECK_THAT(plugin.placeInBeat(), WithinAbs(beat - std::floor(beat), 0.002));
    }
}

TEST_CASE("Modulators go on at the tempo of a DAW that has stopped", "[app][modulators]") {
    ModulatedPlugin plugin;
    FakeDaw daw;
    plugin.processor.setPlayHead(&daw);
    daw.position.setBpm(60.0);
    daw.position.setIsPlaying(false);
    daw.position.setPpqPosition(7.9); // Stays there, and must not hold the modulators.

    for (int i = 0; i < 375; ++i) { // Half a second.
        plugin.play();
    }

    CHECK_THAT(plugin.placeInBeat(), WithinAbs(0.5, 0.002));
}

TEST_CASE("Modulators play on without a tempo from the DAW", "[app][modulators]") {
    ModulatedPlugin plugin;
    FakeDaw daw;
    plugin.processor.setPlayHead(&daw);

    for (int i = 0; i < 188; ++i) { // A quarter of a second, half a beat at 120.
        plugin.play();
    }

    CHECK_THAT(plugin.placeInBeat(), WithinAbs(0.5, 0.003));
}

TEST_CASE("In the app, modulators follow the metronome even when it is off", "[app][modulators]") {
    const bool isOn = GENERATE(false, true);
    CAPTURE(isOn);
    ModulatedPlugin plugin;
    Metronome metronome;
    MetronomePlayHead playHead{metronome};
    metronome.setTempo(60.0);
    metronome.setOn(isOn);
    metronome.prepare(sampleRate, blockSize);
    playHead.prepare(sampleRate, blockSize);
    plugin.processor.setPlayHead(&playHead);
    std::vector<float> guitar(blockSize);
    std::vector<float> output(blockSize);
    std::array<float*, 1> channels{output.data()};

    int allocations = 0;
    for (int i = 0; i < 375 + 6 * 750; ++i) { // Half a second after one and a half bars.
        const tests::AllocationGuard guard;
        playHead.beforeRig(guitar);
        allocations += guard.allocationCount();
        plugin.play();
        metronome.afterRig(engine::AudioBlock{channels.data(), 1, blockSize});
    }

    CHECK(allocations == 0);
    CHECK_THAT(plugin.placeInBeat(), WithinAbs(0.5, 0.002));
    CHECK_THAT(*playHead.getPosition()->getBpm(), WithinAbs(60.0, 0.01));
    CHECK_THAT(*playHead.getPosition()->getPpqPosition(), WithinAbs(6.5, 0.003));
    plugin.processor.setPlayHead(nullptr);
}

TEST_CASE("An exported take starts with a beat at its tempo", "[app][modulators][recorder]") {
    const tests::TemporaryFolder folder;
    const auto source = tests::toFile(folder.path() / "dry.wav");
    tests::writeSound(source, {std::vector<float>(96000, 0.1F)}, sampleRate);
    ModulatedPlugin plugin;
    auto& rig = plugin.processor.rigController();
    rig.setModulatorParameter(0, LfoSetting::shape, static_cast<float>(LfoShape::square));
    rig.setModulation(rig.units().front().instanceId, 0, 0, 0.1F);
    TakeExporter::Job job{
        .source = source,
        .destination = tests::toFile(folder.path() / "out.wav"),
        .rig = {},
        .beatsPerMinute = 60.0,
    };
    plugin.processor.getStateInformation(job.rig);
    TakeExporter exporter;

    exporter.start(job);
    REQUIRE(tests::waitUntil([&] { return !exporter.isRunning(); }));

    REQUIRE(exporter.takeResult()->status == TakeExporter::Result::Status::done);
    const auto sound = tests::readSound(job.destination);
    REQUIRE(sound.front().size() >= 96000);
    // Loud in the first half of each beat and quiet in the second.
    CHECK(sound[0][12000] > 0.15F);
    CHECK(sound[0][36000] < 0.06F);
    CHECK_THAT(sound[0][60000], WithinAbs(sound[0][12000], 1e-4));
    CHECK_THAT(sound[0][84000], WithinAbs(sound[0][36000], 1e-4));
}
