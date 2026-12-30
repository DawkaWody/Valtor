#include "standalone/LiveOutputHelp.h"

#include "ui/theme/Colours.h"

namespace valtor::standalone {

namespace {

constexpr int width = 600;
constexpr int height = 460;
constexpr int padding = 12;
constexpr float fontHeight = 16.0F;

#if JUCE_WINDOWS
constexpr auto thisSystem = HelpSystem::windows;
#else
constexpr auto thisSystem = HelpSystem::pipeWire;
#endif

juce::String pipeWireHelp() {
    return TRANS(
        "Other programs can use Valtor like a microphone. This needs PipeWire, which most "
        "current Linux systems have. You keep hearing yourself without extra delay.\n"
        "\n"
        "1. In Valtor's audio settings, choose JACK as the audio device type.\n"
        "\n"
        "2. Open a terminal and create a virtual microphone:\n"
        "\n"
        "pactl load-module module-null-sink media.class=Audio/Source/Virtual "
        "sink_name=valtor_mic channel_map=front-left,front-right\n"
        "\n"
        "3. Connect Valtor to it:\n"
        "\n"
        "pw-link Valtor:out_1 valtor_mic:input_FL\n"
        "pw-link Valtor:out_2 valtor_mic:input_FR\n"
        "\n"
        "4. Choose valtor_mic as the microphone in your browser or recorder. In OBS, add an "
        "audio input capture and choose it there.\n"
        "\n"
        "Repeat step 3 after restarting Valtor or changing its audio device, and all steps "
        "after restarting the computer. Programs with a patchbay, such as qpwgraph, can make "
        "the connections of step 3 with the mouse.\n"
        "\n"
        "In calls, switch off noise suppression and echo cancellation. They take the guitar "
        "for noise."
    );
}

juce::String windowsHelp() {
    return TRANS(
        "Other programs can use Valtor like a microphone. This needs a virtual audio cable, "
        "a separate program that you install yourself.\n"
        "\n"
        "1. Install a virtual cable, for example VB-CABLE (free, donations welcome) from "
        "vb-audio.com/Cable, and restart the computer.\n"
        "\n"
        "2. In Valtor's audio settings, choose Windows Audio as the audio device type, your "
        "audio interface as the input and CABLE Input as the output. Then switch the sound on "
        "again.\n"
        "\n"
        "3. In the other program, choose CABLE Output as the microphone.\n"
        "\n"
        "4. To hear yourself, open Windows' sound settings, then More sound settings, "
        "Recording, CABLE Output, Properties, Listen. Tick \"Listen to this device\" and choose "
        "your headphones. This adds a delay that you will notice while playing.\n"
        "\n"
        "Valtor plays to one device at a time. With ASIO that is always your audio interface, "
        "so the cable doesn't work with ASIO. If your interface has a loopback input, keep "
        "ASIO and choose that input in the other program instead. You then need no cable and "
        "have no extra delay.\n"
        "\n"
        "OBS can also record Valtor without a cable while Valtor uses Windows Audio: add an "
        "Application Audio Capture and choose Valtor.\n"
        "\n"
        "In calls, switch off noise suppression and echo cancellation. They take the guitar "
        "for noise."
    );
}

} // namespace

juce::String liveOutputHelp(HelpSystem system) {
    return system == HelpSystem::windows ? windowsHelp() : pipeWireHelp();
}

LiveOutputHelp::LiveOutputHelp(HelpSystem system) {
    text.setMultiLine(true);
    text.setReadOnly(true);
    text.setCaretVisible(false);
    text.setTitle(TRANS("Use Valtor in other programs"));
    text.setFont(juce::FontOptions{fontHeight});
    text.setText(liveOutputHelp(system), juce::dontSendNotification);
    addAndMakeVisible(text);
    setSize(width, height);
}

void LiveOutputHelp::resized() {
    text.setBounds(getLocalBounds().reduced(padding));
}

void LiveOutputHelp::open(juce::Component& nextTo) {
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(std::make_unique<LiveOutputHelp>(thisSystem).release());
    options.dialogTitle = TRANS("Use Valtor in other programs");
    options.dialogBackgroundColour = ui::colours::background;
    options.componentToCentreAround = &nextTo;
    options.launchAsync();
}

} // namespace valtor::standalone
