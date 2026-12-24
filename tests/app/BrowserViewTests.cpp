#include "engine/units/UnitRegistry.h"
#include "model/library/BuiltInPresets.h"
#include "tests/support/TemporaryFolder.h"
#include "ui/browser/BrowserView.h"

#include <catch2/catch_test_macros.hpp>

using valtor::engine::RigPlayer;
using valtor::model::builtInPresets;
using valtor::model::PresetLibrary;
using valtor::model::RigController;
using valtor::tests::TemporaryFolder;
using valtor::ui::BrowserView;
using valtor::ui::SavePresetPanel;

namespace {

struct Session {
    TemporaryFolder folder;
    RigPlayer player;
    RigController rig{player};
    BrowserView browser{rig, folder.path()};
};

} // namespace

TEST_CASE("BrowserView lists every unit and adds the one found", "[app][browser]") {
    Session session;
    std::string added;
    session.browser.onUnitChosen = [&added](std::string_view id) { added = id; };
    CHECK(session.browser.listedNames().size() == valtor::engine::allUnitDescriptions().size());

    session.browser.search("overdrive");
    session.browser.useSelected();

    CHECK(session.browser.listedNames() == std::vector<std::string>{"Mid-push Overdrive"});
    CHECK(added == "drive.midPushOverdrive");
}

TEST_CASE("BrowserView loads a preset into the rig", "[app][browser]") {
    Session session;
    bool wasNotified = false;
    session.browser.onPresetLoaded = [&wasNotified] { wasNotified = true; };
    const auto expected = builtInPresets().back();

    session.browser.showPage(BrowserView::Page::presets);
    session.browser.selectName(expected.name);
    session.browser.useSelected();

    CHECK(wasNotified);
    CHECK(session.rig.units().size() == expected.units.start.size());
}

TEST_CASE("BrowserView remembers favourites for the next time", "[app][browser]") {
    Session session;
    session.browser.search("reverb");
    session.browser.toggleFavourite();

    const valtor::model::Favourites saved{session.folder.path() / "favourites.json"};

    CHECK(saved.contains("unit/reverb.room"));
}

TEST_CASE("SavePresetPanel saves, and asks before replacing", "[app][browser]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path()};
    const auto builtIn = library.presets().size();
    SavePresetPanel panel{library};
    int timesSaved = 0;
    panel.onSaved = [&timesSaved] { ++timesSaved; };

    panel.setPresetName("Mine");
    panel.save();
    CHECK(timesSaved == 1);
    CHECK(library.presets().size() == builtIn + 1);

    panel.open();
    panel.setPresetName("Mine");
    panel.save();
    CHECK(timesSaved == 1);
    panel.save();
    CHECK(timesSaved == 2);
    CHECK(library.presets().size() == builtIn + 1);
}

TEST_CASE("SavePresetPanel refuses an empty name", "[app][browser]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path()};
    const auto builtIn = library.presets().size();
    SavePresetPanel panel{library};

    panel.save();

    CHECK(library.presets().size() == builtIn);
}
