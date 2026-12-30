#include "plugin/ValtorProcessor.h"
#include "standalone/MainWindow.h"
#include "standalone/SettingsFile.h"
#include "standalone/StandaloneView.h"
#include "standalone/audio/AudioSession.h"
#include "standalone/practice/BackingTrackPanel.h"
#include "standalone/practice/BackingTrackPlayer.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace valtor::standalone {

namespace {

constexpr auto soundKey = "lastSound";

} // namespace

class ValtorApplication final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "Valtor"; }

    const juce::String getApplicationVersion() override { return VALTOR_VERSION; }

    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise(const juce::String& /*commandLine*/) override {
        settings = openSettings();

        processor = std::make_unique<plugin::ValtorProcessor>();
        restoreSound();
        backingTrack = std::make_unique<BackingTrackPlayer>();
        // The backing track comes last, so that the other tools don't hear it.
        const std::vector<AudioTool*> audioTools{backingTrack.get()};
        session = std::make_unique<AudioSession>(*processor, *settings, audioTools);

        std::vector<ToolPanel> toolPanels;
        toolPanels.push_back(
            {TRANS("Backing track"), std::make_unique<BackingTrackPanel>(*backingTrack)}
        );
        window = std::make_unique<MainWindow>(
            getApplicationName(),
            std::make_unique<StandaloneView>(*processor, *session, std::move(toolPanels))
        );
    }

    void shutdown() override {
        // The window uses the session, and the session plays the processor and the tools.
        window.reset();
        session.reset();
        backingTrack.reset();
        saveSound();
        processor.reset();
        settings.reset();
    }

private:
    void restoreSound() {
        const auto json = settings->getValue(soundKey).toStdString();
        processor->setStateInformation(json.data(), static_cast<int>(json.size()));
    }

    void saveSound() {
        juce::MemoryBlock json;
        processor->getStateInformation(json);
        settings->setValue(soundKey, json.toString());
    }

    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<plugin::ValtorProcessor> processor;
    std::unique_ptr<BackingTrackPlayer> backingTrack;
    std::unique_ptr<AudioSession> session;
    std::unique_ptr<MainWindow> window;
};

} // namespace valtor::standalone

START_JUCE_APPLICATION(valtor::standalone::ValtorApplication)
