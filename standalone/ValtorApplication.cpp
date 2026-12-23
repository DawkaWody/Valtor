#include "plugin/ValtorProcessor.h"
#include "standalone/MainWindow.h"
#include "standalone/StandaloneView.h"
#include "standalone/audio/AudioSession.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace valtor::standalone {

namespace {

#if JUCE_WINDOWS
constexpr auto settingsFolder = "Valtor";
#else
constexpr auto settingsFolder = "valtor";
#endif

} // namespace

class ValtorApplication final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "Valtor"; }

    const juce::String getApplicationVersion() override { return VALTOR_VERSION; }

    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise(const juce::String& /*commandLine*/) override {
        juce::PropertiesFile::Options options;
        options.applicationName = "Valtor";
        options.filenameSuffix = ".settings";
        options.folderName = settingsFolder;
        settings.setStorageParameters(options);

        processor = std::make_unique<plugin::ValtorProcessor>();
        session = std::make_unique<AudioSession>(*processor, *settings.getUserSettings());
        window = std::make_unique<MainWindow>(
            getApplicationName(), std::make_unique<StandaloneView>(*processor, *session)
        );
    }

    void shutdown() override {
        // The window uses the session, and the session plays the processor.
        window.reset();
        session.reset();
        processor.reset();
        settings.closeFiles();
    }

private:
    juce::ApplicationProperties settings;
    std::unique_ptr<plugin::ValtorProcessor> processor;
    std::unique_ptr<AudioSession> session;
    std::unique_ptr<MainWindow> window;
};

} // namespace valtor::standalone

START_JUCE_APPLICATION(valtor::standalone::ValtorApplication)
