#include "standalone/recorder/TakeExporter.h"
#include "tests/support/CaptureBuilder.h"
#include "tests/support/SoundFiles.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::plugin::ValtorProcessor;
using valtor::standalone::TakeExporter;
using valtor::tests::readSound;
using valtor::tests::TemporaryFolder;
using valtor::tests::toFile;
using valtor::tests::waitUntil;
using valtor::tests::writeSound;
using Status = TakeExporter::Result::Status;

namespace {

TakeExporter::Result finish(TakeExporter& exporter) {
    REQUIRE(waitUntil([&] { return !exporter.isRunning(); }));
    const auto result = exporter.takeResult();
    REQUIRE(result);
    return *result;
}

/// A click in the middle of silence shows every delay.
std::vector<float> click(int length, int position) {
    std::vector<float> samples(static_cast<std::size_t>(length), 0.0F);
    samples[static_cast<std::size_t>(position)] = 0.5F;
    return samples;
}

std::size_t loudestSample(const std::vector<float>& samples) {
    const auto loudest =
        std::ranges::max_element(samples, {}, [](float sample) { return std::abs(sample); });
    return static_cast<std::size_t>(loudest - samples.begin());
}

juce::MemoryBlock stateOf(ValtorProcessor& processor) {
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    return state;
}

} // namespace

TEST_CASE("TakeExporter copies the recorded sound to WAV and FLAC", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto source = toFile(folder.path() / "wet.wav");
    std::vector<float> left(5000);
    for (std::size_t i = 0; i < left.size(); ++i) {
        left[i] = static_cast<float>(std::sin(static_cast<double>(i) * 0.05)) * 0.9F;
    }
    const std::vector<float> right(5000, -0.25F);
    writeSound(source, {left, right}, 44100.0);
    TakeExporter exporter;

    for (const auto* name : {"copy.wav", "copy.flac"}) {
        const auto destination = toFile(folder.path() / name);
        exporter.start({.source = source, .destination = destination, .rig = {}});
        const auto result = finish(exporter);

        CHECK(result.status == Status::done);
        CHECK_THAT(result.peak, WithinAbs(0.9, 0.001));
        const auto copy = readSound(destination);
        REQUIRE((copy.size() == 2 && copy[0].size() == 5000));
        float largestError = 0.0F;
        for (std::size_t i = 0; i < left.size(); ++i) {
            largestError = std::max(largestError, std::abs(copy[0][i] - left[i]));
        }
        CHECK(largestError < 1.0e-6F);
        CHECK_THAT(copy[1][77], WithinAbs(-0.25, 1e-6));
    }
}

TEST_CASE("TakeExporter cuts the delay of the rig", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto source = toFile(folder.path() / "dry.wav");
    writeSound(source, {click(20000, 7000)}, 44100.0);
    const auto capture = valtor::tests::CaptureBuilder::write(
        valtor::tests::CaptureBuilder::identity(), folder.path(), "capture.nam"
    );
    ValtorProcessor live;
    auto& rig = live.rigController();
    rig.restore({});
    live.prepareToPlay(44100.0, 64);
    const auto id = rig.addUnit("amp.neuralCapture", 0);
    REQUIRE((id && rig.loadFile(*id, capture)));
    live.notifyRigEdited();
    REQUIRE(live.getLatencySamples() > 10);
    const auto destination = toFile(folder.path() / "out.wav");
    TakeExporter exporter;

    exporter.start({.source = source, .destination = destination, .rig = stateOf(live)});
    const auto result = finish(exporter);

    CHECK(result.status == Status::done);
    const auto sound = readSound(destination);
    REQUIRE((sound.size() == 2 && sound[0].size() >= 20000));
    CHECK(std::abs(static_cast<int>(loudestSample(sound[0])) - 7000) <= 1);
}

TEST_CASE("TakeExporter keeps echoes after the end of the take", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto source = toFile(folder.path() / "dry.wav");
    writeSound(source, {click(24000, 23000)}, 48000.0);
    ValtorProcessor live;
    live.rigController().restore({{
        .unitId = "delay.digital",
        .parameters = {{"time", 1000.0F}, {"feedback", 50.0F}, {"mix", 50.0F}},
        .file = {},
    }});
    const auto destination = toFile(folder.path() / "out.wav");
    TakeExporter exporter;

    exporter.start({.source = source, .destination = destination, .rig = stateOf(live)});
    const auto result = finish(exporter);

    CHECK(result.status == Status::done);
    const auto sound = readSound(destination);
    REQUIRE(sound.size() == 2);
    // At least three echoes, one second apart, and an end within the limit.
    CHECK(sound[0].size() > 23000 + 3 * 48000);
    CHECK(sound[0].size() < 24000 + 30 * 48000);
}

TEST_CASE("TakeExporter adds no silence without echoes", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto source = toFile(folder.path() / "dry.wav");
    writeSound(source, {click(24000, 100)}, 48000.0);
    ValtorProcessor live;
    live.rigController().restore({});
    const auto destination = toFile(folder.path() / "out.wav");
    TakeExporter exporter;

    exporter.start({.source = source, .destination = destination, .rig = stateOf(live)});

    CHECK(finish(exporter).status == Status::done);
    const auto sound = readSound(destination);
    REQUIRE(sound.size() == 2);
    CHECK(sound[0].size() >= 24000);
    CHECK(sound[0].size() < 24000 + 1024);
}

TEST_CASE("TakeExporter reports problems and leaves the old file", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto source = toFile(folder.path() / "wet.wav");
    writeSound(source, {std::vector<float>(100, 0.5F)}, 48000.0);
    const auto existing = toFile(folder.path() / "old.wav");
    REQUIRE(existing.replaceWithText("old"));
    TakeExporter exporter;

    exporter.start(
        {.source = toFile(folder.path() / "missing.wav"), .destination = existing, .rig = {}}
    );
    CHECK(finish(exporter).status == Status::cannotRead);
    CHECK(existing.loadFileAsString() == "old");

    exporter.start(
        {.source = source, .destination = toFile(folder.path() / "missing" / "out.wav"), .rig = {}}
    );
    CHECK(finish(exporter).status == Status::cannotWrite);
}

TEST_CASE("TakeExporter can be cancelled", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto source = toFile(folder.path() / "dry.wav");
    writeSound(source, {std::vector<float>(4800000, 0.1F)}, 48000.0);
    ValtorProcessor live;
    const auto destination = toFile(folder.path() / "out.wav");
    TakeExporter exporter;

    exporter.start({.source = source, .destination = destination, .rig = stateOf(live)});
    exporter.cancel();

    CHECK(finish(exporter).status == Status::cancelled);
    CHECK_FALSE(destination.exists());
    CHECK(folder.path().empty() == false);
    CHECK(toFile(folder.path()).getNumberOfChildFiles(juce::File::findFiles) == 1);
}
