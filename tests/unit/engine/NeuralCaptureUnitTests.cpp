#include "engine/units/amp/NeuralCaptureUnit.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/CaptureBuilder.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TestAudio.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

using Catch::Matchers::WithinAbs;
using namespace valtor::engine;
using namespace valtor::tests;
using Json = nlohmann::json;

namespace {

ProcessSpec specFor(double sampleRate, int maximumBlockSize = 512, int numChannels = 1) {
    return {
        .sampleRate = sampleRate,
        .maximumBlockSize = maximumBlockSize,
        .numChannels = numChannels,
    };
}

void load(NeuralCaptureUnit& unit, const Json& file) {
    const TemporaryFolder folder;
    REQUIRE(unit.loadFile(CaptureBuilder::write(file, folder.path(), "test.nam")));
}

float sineAt(double frequency, double position, double sampleRate) {
    return static_cast<float>(
        0.5 * std::sin(2.0 * std::numbers::pi * frequency * position / sampleRate)
    );
}

/// The capture types that play, each in the shape that real files have.
struct Example {
    std::string name;
    Json file;
};

Example nextExample() {
    return GENERATE(
        Example{"standard", CaptureBuilder::standardWaveNet()},
        Example{"A2 full", CaptureBuilder::fullA2()},
        Example{"A2 lite", CaptureBuilder::liteA2()},
        Example{"gated", CaptureBuilder::gatedWaveNet()},
        Example{"LSTM", CaptureBuilder::lstm()},
        Example{
            "container",
            CaptureBuilder::container(CaptureBuilder::lstm(), CaptureBuilder::gatedWaveNet())
        }
    );
}

} // namespace

TEST_CASE("The capture unit passes the sound through without a file", "[engine][units]") {
    NeuralCaptureUnit unit;
    unit.prepare(specFor(44100.0));
    TestAudio audio{1, 512};
    audio.fillWithSine(440.0F, 0.5F, 44100.0);
    const auto before = audio.channel(0);

    unit.process(audio.block());

    CHECK(audio.channel(0) == before);
    CHECK(unit.latencySamples() == 0);
}

TEST_CASE("The capture unit calculates what the network describes", "[engine][units]") {
    constexpr float gain = 4.0F;
    NeuralCaptureUnit unit;
    load(unit, CaptureBuilder::distortion(gain));
    unit.prepare(specFor(48000.0));
    TestAudio audio{1, 512};
    audio.fillWithSine(3000.0F, 0.5F, 48000.0);
    const auto input = audio.channel(0);

    unit.process(audio.block());

    CHECK(unit.latencySamples() == 0);
    for (std::size_t i = 0; i < input.size(); ++i) {
        // The filter against DC changes a high note by a tiny amount.
        CHECK_THAT(audio.channel(0)[i], WithinAbs(std::tanh(gain * input[i]), 0.01));
    }
}

TEST_CASE("The capture unit's delay is exactly what it reports", "[engine][units]") {
    const double sampleRate =
        GENERATE(22050.0, 44100.0, 47999.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0);
    const int captureRate = GENERATE(44100, 48000, 96000);
    CAPTURE(sampleRate, captureRate);
    auto file = CaptureBuilder::identity();
    file["sample_rate"] = captureRate;
    NeuralCaptureUnit unit;
    load(unit, file);
    unit.prepare(specFor(sampleRate));
    const auto numSamples = static_cast<int>(sampleRate / 4.0);
    constexpr double frequency = 5000.0;
    TestAudio audio{1, numSamples};
    for (int i = 0; i < numSamples; ++i) {
        audio.channel(0)[static_cast<std::size_t>(i)] = sineAt(frequency, i, sampleRate);
    }

    playInBlocks(unit, audio);

    const int latency = unit.latencySamples();
    CHECK((latency == 0) == (sampleRate == captureRate));
    CHECK(latency < 0.003 * sampleRate);
    float largestError = 0.0F;
    for (int i = numSamples / 2; i < numSamples; ++i) {
        const float expected = sineAt(frequency, i - latency, sampleRate);
        const float output = audio.channel(0)[static_cast<std::size_t>(i)];
        largestError = std::max(largestError, std::abs(output - expected));
    }
    // A tenth of a sample at 192 kHz would already cause an error of 0.008. The
    // filter against DC causes up to 0.0005.
    CHECK(largestError < 0.001F);
}

TEST_CASE("The capture unit sounds the same with any block size", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 192000.0);
    CAPTURE(sampleRate);
    NeuralCaptureUnit inSmallBlocks;
    NeuralCaptureUnit inOneBlock;
    constexpr int numSamples = 8192;
    TestAudio smallBlocks{1, numSamples};
    TestAudio oneBlock{1, numSamples};
    for (auto* unit : {&inSmallBlocks, &inOneBlock}) {
        load(*unit, CaptureBuilder::standardWaveNet());
        unit->prepare(specFor(sampleRate, numSamples));
    }
    smallBlocks.fillWithSine(110.0F, 0.5F, sampleRate);
    oneBlock.fillWithSine(110.0F, 0.5F, sampleRate);

    int start = 0;
    for (int size = 0; start < numSamples; size = (size + 7) % 61) {
        const int length = std::min(size, numSamples - start);
        const std::array channels{smallBlocks.channel(0).data() + start};
        inSmallBlocks.process({channels.data(), 1, length});
        start += length;
    }
    inOneBlock.process(oneBlock.block());

    float largestDifference = 0.0F;
    for (std::size_t i = 0; i < numSamples; ++i) {
        const float difference = smallBlocks.channel(0)[i] - oneBlock.channel(0)[i];
        largestDifference = std::max(largestDifference, std::abs(difference));
    }
    CHECK(largestDifference < 1.0e-4F * oneBlock.peak());
}

TEST_CASE("Every capture type is safe on the audio thread", "[engine][units]") {
    const auto example = nextExample();
    const double sampleRate = GENERATE(44100.0, 48000.0);
    const int blockSize = GENERATE(1, 100, 1024);
    CAPTURE(example.name, sampleRate, blockSize);
    NeuralCaptureUnit unit;
    load(unit, example.file);
    unit.prepare(specFor(sampleRate, blockSize, 2));
    TestAudio audio{2, blockSize};
    bool isFinite = true;
    float peak = 0.0F;
    int allocations = 0;

    for (int i = 0; i < 40; ++i) {
        audio.fillWithSine(110.0F, 1.0F, sampleRate);
        if (i == 20) {
            audio.fill(std::numeric_limits<float>::quiet_NaN());
        }
        {
            const AllocationGuard guard;
            unit.setParameter(NeuralCaptureUnit::inputLevel, i % 2 == 0 ? 24.0F : -24.0F);
            unit.setParameter(NeuralCaptureUnit::outputLevel, i % 3 == 0 ? 24.0F : -24.0F);
            if (i == 30) {
                unit.reset();
            }
            unit.process(audio.block());
            allocations += guard.allocationCount();
        }
        isFinite = isFinite && audio.isFinite();
        peak = std::max(peak, audio.peak());
    }

    CHECK(isFinite);
    CHECK(allocations == 0);
    CHECK((blockSize == 1 || peak > 0.0F));
}

TEST_CASE("A capture plays silence for silence", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0);
    NeuralCaptureUnit unit;
    // Without input, this network plays tanh(1).
    load(unit, CaptureBuilder::neuron({.activation = "Tanh", .bias = 1.0F}));
    unit.prepare(specFor(sampleRate));
    TestAudio audio{1, 4096};

    unit.process(audio.block());

    CHECK(audio.peak() < 1e-6F);
}

TEST_CASE("Resetting a capture forgets earlier sound", "[engine][units]") {
    const auto file = GENERATE(CaptureBuilder::standardWaveNet(), CaptureBuilder::fullA2());
    NeuralCaptureUnit unit;
    load(unit, file);
    unit.prepare(specFor(44100.0));
    TestAudio audio{1, 2048};
    audio.fillWithSine(110.0F, 0.5F, 44100.0);
    unit.process(audio.block());

    unit.reset();
    audio.fill(0.0F);
    unit.process(audio.block());

    CHECK(audio.peak() < 1e-6F);
}

TEST_CASE("Captures are matched to one loudness", "[engine][units]") {
    auto file = CaptureBuilder::identity();
    file["metadata"] = {{"loudness", -30.0}};
    NeuralCaptureUnit unit;
    load(unit, file);
    unit.prepare(specFor(48000.0));
    TestAudio audio{1, 4800};
    audio.fillWithSine(1000.0F, 0.1F, 48000.0);

    unit.process(audio.block());

    // 6 dB louder, to reach -24 dB.
    CHECK_THAT(audio.peak(), WithinAbs(0.1995, 0.002));
}

TEST_CASE("The capture unit's knobs change the level before and after", "[engine][units]") {
    NeuralCaptureUnit unit;
    load(unit, CaptureBuilder::distortion(1.0F));
    unit.prepare(specFor(48000.0));
    unit.setParameter(NeuralCaptureUnit::inputLevel, 24.0F);
    unit.setParameter(NeuralCaptureUnit::outputLevel, -20.0F);
    unit.reset();
    TestAudio audio{1, 480};
    audio.fillWithSine(1000.0F, 1.0F, 48000.0);

    unit.process(audio.block());

    // The input drives the distortion to its limit of 1, and the output reduces it.
    CHECK_THAT(audio.peak(), WithinAbs(0.1, 0.005));
}

TEST_CASE("An unusable file leaves the capture playing", "[engine][units]") {
    const TemporaryFolder folder;
    auto silent = CaptureBuilder::identity();
    silent["weights"] = std::vector<float>(9, 0.0F);
    auto damaged = CaptureBuilder::identity();
    damaged.erase("weights");
    NeuralCaptureUnit unit;
    load(unit, CaptureBuilder::distortion(4.0F));

    CHECK_FALSE(unit.loadFile(CaptureBuilder::write(silent, folder.path(), "silent.nam")));
    CHECK(unit.fileProblem() == FileProblem::damaged);
    CHECK_FALSE(unit.loadFile(CaptureBuilder::write(damaged, folder.path(), "damaged.nam")));
    CHECK_FALSE(unit.loadFile(folder.path() / "missing.nam"));
    CHECK(unit.fileProblem() == FileProblem::unreadable);

    unit.prepare(specFor(48000.0));
    TestAudio audio{1, 480};
    audio.fillWithSine(1000.0F, 1.0F, 48000.0);
    unit.process(audio.block());
    CHECK_THAT(audio.peak(), WithinAbs(1.0, 0.02));
}

TEST_CASE("Captures with extreme weights stay finite", "[engine][units]") {
    auto file = GENERATE(CaptureBuilder::standardWaveNet(), CaptureBuilder::lstm());
    file["config"].contains("layers") ? file["config"]["layers"][0]["activation"] = "ReLU"
                                      : file["metadata"] = Json{};
    for (auto& weight : file["weights"]) {
        weight = 9999.0;
    }
    const TemporaryFolder folder;
    NeuralCaptureUnit unit;

    // It may be refused or played, but must do no harm.
    const bool wasLoaded = unit.loadFile(CaptureBuilder::write(file, folder.path(), "extreme.nam"));
    unit.prepare(specFor(48000.0));
    TestAudio audio{1, 4096};
    audio.fillWithSine(110.0F, 1.0F, 48000.0);
    unit.process(audio.block());

    CAPTURE(wasLoaded);
    CHECK(audio.isFinite());
}
