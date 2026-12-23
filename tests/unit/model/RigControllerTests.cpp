#include "model/rig/RigController.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::RigPlayer;
using valtor::tests::TestAudio;
using namespace valtor::model;

namespace {

constexpr auto levelId = "utility.level";
constexpr int blockSize = 64;

std::vector<InstanceId> order(const RigController& rig) {
    std::vector<InstanceId> ids;
    for (const auto& unit : rig.units()) {
        ids.push_back(unit.instanceId);
    }
    return ids;
}

} // namespace

TEST_CASE("RigController adds, moves and removes units", "[model][rig]") {
    RigPlayer player;
    RigController rig{player};
    const auto a = rig.addUnit(levelId, 0).value();
    const auto b = rig.addUnit(levelId, 1).value();
    const auto c = rig.addUnit(levelId, 99).value();
    REQUIRE(order(rig) == std::vector{a, b, c});

    rig.moveUnit(a, 2);
    CHECK(order(rig) == std::vector{b, c, a});
    rig.moveUnit(a, 0);
    CHECK(order(rig) == std::vector{a, b, c});
    rig.removeUnit(b);
    CHECK(order(rig) == std::vector{a, c});
}

TEST_CASE("RigController ignores unknown units", "[model][rig]") {
    RigPlayer player;
    RigController rig{player};

    CHECK_FALSE(rig.addUnit("does.notExist", 0).has_value());
    rig.removeUnit(42);
    rig.moveUnit(42, 0);
    rig.setParameter(42, 0, 1.0F);

    CHECK(rig.units().empty());
}

TEST_CASE("RigController restores the rig it saved", "[model][rig]") {
    RigPlayer player;
    RigController rig{player};
    const auto id = rig.addUnit(levelId, 0).value();
    rig.addUnit(levelId, 1);
    rig.setParameter(id, 0, -20.0F);
    rig.setBypassed(id, true);
    const auto saved = rig.state();

    RigPlayer otherPlayer;
    RigController other{otherPlayer};
    other.restore(saved);

    CHECK(other.state() == saved);
}

TEST_CASE("RigController clamps values and drops unknown units on restore", "[model][rig]") {
    RigPlayer player;
    RigController rig{player};

    rig.restore({
        {.unitId = "from.theFuture", .parameters = {}, .file = {}},
        {.unitId = levelId, .parameters = {{"level", 999.0F}, {"unknown", 1.0F}}, .file = {}},
    });

    const auto units = rig.units();
    REQUIRE(units.size() == 1);
    CHECK(units[0].parameters == std::vector{12.0F});
}

TEST_CASE("RigController remembers a file it could not load", "[model][rig]") {
    RigPlayer player;
    RigController rig{player};

    rig.restore({{.unitId = levelId, .parameters = {}, .file = "/missing.wav"}});

    CHECK(rig.units()[0].isFileMissing);
    CHECK(rig.state()[0].file == "/missing.wav");
}

TEST_CASE("RigController changes are heard", "[model][rig]") {
    RigPlayer player;
    RigController rig{player};
    const auto id = rig.addUnit(levelId, 0).value();
    rig.setParameter(id, 0, -20.0F);
    rig.prepare({.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2});
    TestAudio audio{2, blockSize, 1.0F};

    player.process(audio.block());

    CHECK_THAT(audio.channel(1).front(), WithinAbs(0.1, 1e-5));
    CHECK_THAT(rig.takePeak(id), WithinAbs(0.1, 1e-5));
}

TEST_CASE("RigController announces structural changes", "[model][rig]") {
    RigPlayer player;
    RigController rig{player};
    const int before = rig.structureRevision();

    rig.addUnit(levelId, 0);

    CHECK(rig.structureRevision() != before);
}
