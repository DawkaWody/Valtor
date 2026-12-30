#include "plugin/ValtorProcessor.h"
#include "standalone/MainWindow.h"
#include "standalone/SettingsFile.h"
#include "standalone/StandaloneView.h"
#include "standalone/audio/AudioSession.h"
#include "standalone/recorder/RecordPanel.h"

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
        sessions = std::make_unique<SessionShelf>(
            *settings,
            juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Valtor")
        );
        takes = std::make_unique<TakeDesk>(*processor, *sessions);
        // The recorder comes first, so that it doesn't record what other tools add.
        session = std::make_unique<AudioSession>(
            *processor, *settings, std::vector<AudioTool*>{&takes->recorder(), &takes->player()}
        );

        std::vector<ToolPanel> panels;
        panels.push_back({TRANS("Record"), std::make_unique<RecordPanel>(*takes)});
        auto view = std::make_unique<StandaloneView>(*processor, *session, std::move(panels));
        if (!sessions->unfinishedTakes().empty()) {
            view->toggleTool(0); // The first panel asks what to do with them.
        }
        window = std::make_unique<MainWindow>(getApplicationName(), std::move(view));
    }

    void shutdown() override {
        // The window uses the session, and the session plays the processor.
        window.reset();
        session.reset();
        takes.reset(); // Finishes a recording, which needs the processor and settings.
        sessions.reset();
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
    std::unique_ptr<SessionShelf> sessions;
    std::unique_ptr<TakeDesk> takes;
    std::unique_ptr<AudioSession> session;
    std::unique_ptr<MainWindow> window;
};

} // namespace valtor::standalone

START_JUCE_APPLICATION(valtor::standalone::ValtorApplication)
