#include "engine/neural/CaptureFile.h"
#include "tests/support/CaptureBuilder.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <functional>
#include <string>

using Catch::Matchers::WithinAbs;
using valtor::engine::Capture;
using valtor::engine::CapturedGear;
using valtor::engine::FileProblem;
using valtor::engine::NetworkType;
using valtor::engine::readCapture;
using valtor::tests::CaptureBuilder;
using valtor::tests::TemporaryFolder;
using Json = nlohmann::json;

namespace {

std::variant<Capture, FileProblem> read(const Json& file) {
    const TemporaryFolder folder;
    return readCapture(CaptureBuilder::write(file, folder.path(), "test.nam"));
}

Capture readGood(const Json& file) {
    auto result = read(file);
    REQUIRE(std::holds_alternative<Capture>(result));
    return std::get<Capture>(std::move(result));
}

FileProblem problemOf(const std::variant<Capture, FileProblem>& result) {
    const auto* const problem = std::get_if<FileProblem>(&result);
    return problem == nullptr ? FileProblem::none : *problem;
}

struct Damage {
    std::string name;
    FileProblem expected;
    std::function<void(Json&)> apply;
};

Json& firstGroup(Json& file) {
    return file["config"]["layers"][0];
}

} // namespace

TEST_CASE("Captures of all common shapes can be read", "[engine][capture]") {
    CHECK(readGood(CaptureBuilder::standardWaveNet()).weights.size() == 13802);
    CHECK(readGood(CaptureBuilder::fullA2()).weights.size() == 12146);
    CHECK(readGood(CaptureBuilder::liteA2()).weights.size() == 1871);
    CHECK(readGood(CaptureBuilder::gatedWaveNet()).type == NetworkType::waveNet);
    CHECK(readGood(CaptureBuilder::lstm()).type == NetworkType::lstm);
}

TEST_CASE("The largest size in a capture file is used", "[engine][capture]") {
    const auto file = CaptureBuilder::container(CaptureBuilder::liteA2(), CaptureBuilder::fullA2());

    CHECK(readGood(file).weights.size() == 12146);
}

TEST_CASE("A capture that can be slimmed plays at its full size", "[engine][capture]") {
    auto file = CaptureBuilder::gatedWaveNet();
    const auto normal = readGood(file);
    firstGroup(file)["slimmable"] = {{"method", "slice_channels_uniform"}};

    CHECK(readGood(file).shape == normal.shape);
}

TEST_CASE("A capture's metadata is read", "[engine][capture]") {
    auto file = CaptureBuilder::identity();
    file["sample_rate"] = 44100;
    file["metadata"] = {{"loudness", -21.5}, {"gear_type", "amp_cab"}};

    const auto capture = readGood(file);

    CHECK(capture.sampleRate == 44100);
    CHECK(capture.gear == CapturedGear::ampWithCabinet);
    REQUIRE(capture.loudnessDb.has_value());
    CHECK_THAT(*capture.loudnessDb, WithinAbs(-21.5, 1e-6));
}

TEST_CASE("Missing or strange metadata doesn't matter", "[engine][capture]") {
    const Json metadata = GENERATE(
        Json{},
        Json{"text"},
        Json{{"loudness", nullptr}, {"gear_type", nullptr}},
        Json{{"loudness", "loud"}, {"gear_type", 5}},
        Json{{"loudness", 1.0e300}, {"gear_type", "spaceship"}}
    );
    CAPTURE(metadata.dump());
    auto file = CaptureBuilder::identity();
    file["metadata"] = metadata;
    file.erase("sample_rate");

    const auto capture = readGood(file);

    CHECK(capture.sampleRate == 48000);
    CHECK_FALSE(capture.loudnessDb.has_value());
    CHECK(capture.gear == CapturedGear::unknown);
}

TEST_CASE("Unusable captures are refused with a reason", "[engine][capture]") {
    using enum FileProblem;
    const auto damage = GENERATE(
        values<Damage>({
            {"no weights", damaged, [](Json& file) { file.erase("weights"); }},
            {"too few weights", damaged, [](Json& file) { file["weights"].erase(0); }},
            {"too many weights", damaged, [](Json& file) { file["weights"].push_back(0.0); }},
            {"weight is text", damaged, [](Json& file) { file["weights"][3] = "a"; }},
            {"weight is huge", damaged, [](Json& file) { file["weights"][3] = 1.0e200; }},
            {"no version", damaged, [](Json& file) { file.erase("version"); }},
            {"odd version", damaged, [](Json& file) { file["version"] = "new"; }},
            {"newer version", madeByNewerVersion, [](Json& file) { file["version"] = "0.8.0"; }},
            {"older version", unsupportedType, [](Json& file) { file["version"] = "0.4.0"; }},
            {"no type", damaged, [](Json& file) { file.erase("architecture"); }},
            {"type that allocates",
             unsupportedType,
             [](Json& file) { file["architecture"] = "ConvNet"; }},
            {"unknown type", unsupportedType, [](Json& file) { file["architecture"] = "New"; }},
            {"empty container",
             damaged,
             [](Json& file) { file["architecture"] = "SlimmableContainer"; }},
            {"no config", damaged, [](Json& file) { file.erase("config"); }},
            {"config is a list", damaged, [](Json& file) { file["config"] = Json::array(); }},
            {"no layers", damaged, [](Json& file) { file["config"]["layers"] = Json::array(); }},
            {"second network",
             unsupportedType,
             [](Json& file) { file["config"]["condition_dsp"] = Json::object(); }},
            {"no dilations", damaged, [](Json& file) { firstGroup(file).erase("dilations"); }},
            {"empty dilations",
             damaged,
             [](Json& file) { firstGroup(file)["dilations"] = Json::array(); }},
            {"negative dilation",
             damaged,
             [](Json& file) { firstGroup(file)["dilations"][0] = -1; }},
            {"huge channels",
             tooDemanding,
             [](Json& file) { firstGroup(file)["channels"] = 1'000'000; }},
            {"channels overflow",
             tooDemanding,
             [](Json& file) { firstGroup(file)["channels"] = 9'000'000'000'000; }},
            {"groups that don't fit",
             damaged,
             [](Json& file) { firstGroup(file)["input_size"] = 2; }},
            {"unknown activation",
             unsupportedType,
             [](Json& file) { firstGroup(file)["activation"] = "Magic"; }},
            {"extra filter",
             unsupportedType,
             [](Json& file) { firstGroup(file)["conv_pre_film"] = {{"active", true}}; }},
            {"rate is zero", unsupportedSampleRate, [](Json& file) { file["sample_rate"] = 0; }},
            {"rate is text", unsupportedSampleRate, [](Json& file) { file["sample_rate"] = "x"; }},
        })
    );
    CAPTURE(damage.name);
    auto file = CaptureBuilder::identity();
    damage.apply(file);

    CHECK(problemOf(read(file)) == damage.expected);
}

TEST_CASE("Files that aren't captures are refused", "[engine][capture]") {
    const TemporaryFolder folder;
    const auto problemOfText = [&folder](const std::string& text) {
        return problemOf(readCapture(CaptureBuilder::writeText(text, folder.path(), "test.nam")));
    };
    std::string large;
    large.resize(9'000'000, ' ');
    const auto good = CaptureBuilder::identity().dump();

    CHECK(problemOfText("") == FileProblem::damaged);
    CHECK(problemOfText("RIFF") == FileProblem::damaged);
    CHECK(problemOfText("[]") == FileProblem::damaged);
    CHECK(problemOfText(good.substr(0, good.size() / 2)) == FileProblem::damaged);
    CHECK(problemOfText(std::string(100'000, '[')) == FileProblem::damaged);
    CHECK(problemOfText(large) == FileProblem::tooLarge);
    CHECK(problemOf(readCapture(folder.path())) == FileProblem::unreadable);
    CHECK(problemOf(readCapture(folder.path() / "missing.nam")) == FileProblem::unreadable);
}

TEST_CASE("Captures too large to play in real time are refused", "[engine][capture]") {
    auto file = CaptureBuilder::lstm();
    file["config"]["hidden_size"] = 128;
    file["config"]["num_layers"] = 8;

    CHECK(problemOf(read(file)) == FileProblem::tooDemanding);
}
