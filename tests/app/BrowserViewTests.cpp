#include "engine/units/UnitRegistry.h"
#include "model/library/BuiltInPresets.h"
#include "tests/support/TemporaryFolder.h"
#include "ui/browser/BrowserView.h"
#include "ui/theme/Colours.h"
#include "ui/theme/ValtorLookAndFeel.h"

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

/// Saves the picture for a person to look at if VALTOR_SNAPSHOT_DIR is set.
void saveForReview(BrowserView& browser, const juce::String& name) {
    const auto folder = juce::SystemStats::getEnvironmentVariable("VALTOR_SNAPSHOT_DIR", {});
    if (folder.isEmpty()) {
        return;
    }
    valtor::ui::ValtorLookAndFeel lookAndFeel;
    browser.setLookAndFeel(&lookAndFeel);
    browser.setSize(616, 230); // As in the smallest window.
    const juce::Image image{juce::Image::RGB, browser.getWidth(), browser.getHeight(), true};
    {
        juce::Graphics graphics{image};
        graphics.fillAll(valtor::ui::colours::panel);
        browser.paintEntireComponent(graphics, false);
    }
    browser.setLookAndFeel(nullptr);
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    juce::PNGImageFormat{}.writeImageToStream(image, stream);
}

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

TEST_CASE("BrowserView saves an amp and adds it again", "[app][browser][amps]") {
    Session session;
    const auto id = session.rig.addUnit("amp.custom", 0).value();
    session.rig.setParameter(id, 0, 9.0F);
    valtor::model::UnitState added;
    session.browser.onAmpChosen = [&added](const auto& amp) { added = amp; };

    session.browser.saveAmp(session.rig.units().front());
    session.browser.saveAmpPanel().setAmpName("My lead");
    saveForReview(session.browser, "browser-save-amp");
    session.browser.saveAmpPanel().save();
    saveForReview(session.browser, "browser-amps");
    session.browser.search("lead my");
    session.browser.useSelected();

    CHECK(session.browser.listedNames() == std::vector<std::string>{"My lead"});
    CHECK(added.unitId == "amp.custom");
    CHECK(added.parameters["gain"] == 9.0F);
}

TEST_CASE("BrowserView renames an amp, which stays a favourite", "[app][browser][amps]") {
    Session session;
    REQUIRE(session.rig.addUnit("amp.custom", 0).has_value());
    session.browser.saveAmp(session.rig.units().front());
    session.browser.saveAmpPanel().setAmpName("Old");
    session.browser.saveAmpPanel().save();
    session.browser.toggleFavourite(); // The new amp is selected.

    session.browser.renameSelected();
    session.browser.saveAmpPanel().setAmpName("New");
    session.browser.saveAmpPanel().save();

    const valtor::model::AmpLibrary saved{session.folder.path() / "amps"};
    const valtor::model::Favourites favourites{session.folder.path() / "favourites.json"};
    REQUIRE(saved.amps().size() == 1);
    CHECK(saved.amps().front().amp.name == "New");
    CHECK(favourites.contains("amp/New"));
    CHECK_FALSE(favourites.contains("amp/Old"));
}

TEST_CASE("BrowserView deletes an amp only when asked twice", "[app][browser][amps]") {
    Session session;
    REQUIRE(session.rig.addUnit("amp.custom", 0).has_value());
    session.browser.saveAmp(session.rig.units().front());
    session.browser.saveAmpPanel().setAmpName("Short-lived");
    session.browser.saveAmpPanel().save();
    const valtor::model::AmpLibrary saved{session.folder.path() / "amps"};

    session.browser.removeSelected();
    CHECK(saved.amps().size() == 1);
    session.browser.removeSelected();

    CHECK(saved.amps().empty());
    CHECK(session.browser.listedNames().size() == valtor::engine::allUnitDescriptions().size());
}

TEST_CASE("SaveAmpPanel asks before replacing an amp", "[app][browser][amps]") {
    const TemporaryFolder folder;
    const valtor::model::AmpLibrary library{folder.path()};
    valtor::ui::SaveAmpPanel panel{library};
    int timesSaved = 0;
    panel.onSaved = [&timesSaved](const std::string&) { ++timesSaved; };
    valtor::model::SavedAmp amp{.name = {}, .unitId = "amp.custom", .parameters = {}};
    const auto enterName = [&panel, &amp](const char* name) {
        panel.openForSaving(amp);
        panel.setAmpName(name);
        panel.save();
    };

    enterName("  ");
    CHECK(timesSaved == 0);
    enterName("A");
    CHECK(timesSaved == 1);
    amp.parameters["gain"] = 1.0F;
    enterName("A");
    CHECK(timesSaved == 1);
    panel.save();

    CHECK(timesSaved == 2);
    CHECK(library.amps().front().amp.parameters == amp.parameters);
}
