#include "standalone/LiveOutputHelp.h"
#include "ui/theme/ValtorLookAndFeel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using namespace valtor::standalone;

TEST_CASE("The help for live output names what has to be chosen", "[app][help]") {
    const auto linuxHelp = liveOutputHelp(HelpSystem::pipeWire);
    const auto windowsHelp = liveOutputHelp(HelpSystem::windows);

    CHECK(linuxHelp.contains("pw-link Valtor:out_1 valtor_mic:input_FL\n"));
    CHECK(linuxHelp.contains("sink_name=valtor_mic"));
    CHECK(windowsHelp.contains("CABLE Input"));
    CHECK(windowsHelp.contains("CABLE Output"));
}

TEST_CASE("The help for live output draws its text", "[app][help]") {
    const auto system = GENERATE(HelpSystem::pipeWire, HelpSystem::windows);
    valtor::ui::ValtorLookAndFeel lookAndFeel;
    LiveOutputHelp help{system};
    help.setLookAndFeel(&lookAndFeel);

    const auto image = help.createComponentSnapshot(help.getLocalBounds());

    CHECK(image.getWidth() == help.getWidth());
    const auto folder = juce::SystemStats::getEnvironmentVariable("VALTOR_SNAPSHOT_DIR", {});
    if (folder.isNotEmpty()) {
        const juce::String name =
            system == HelpSystem::windows ? "help-windows.png" : "help-linux.png";
        const auto file = juce::File{folder}.getChildFile(name);
        file.deleteFile();
        juce::FileOutputStream stream{file};
        REQUIRE(stream.openedOk());
        juce::PNGImageFormat{}.writeImageToStream(image, stream);
    }
    help.setLookAndFeel(nullptr);
}
