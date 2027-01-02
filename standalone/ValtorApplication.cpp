#include "plugin/ValtorProcessor.h"
#include "standalone/MainWindow.h"
#include "standalone/SettingsFile.h"
#include "standalone/StandaloneView.h"
#include "standalone/audio/AudioSession.h"
#include "standalone/practice/BackingTrackPanel.h"
#include "standalone/practice/BackingTrackPlayer.h"
#include "standalone/practice/MetronomePlayHead.h"
#include "standalone/practice/PracticePanel.h"
#include "standalone/recorder/RecordPanel.h"
#include "standalone/recorder/SessionTrack.h"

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
        // It sets the tempo of the last time, before a session brings its own.
        auto practicePanel = makePracticePanel();
        sessions = std::make_unique<SessionShelf>(
            *settings,
            juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Valtor"),
            metronome
        );
        takes = std::make_unique<TakeDesk>(*processor, *sessions, metronome);
        backingTrack = std::make_unique<BackingTrackPlayer>();
        sessionTrack = std::make_unique<SessionTrack>(*takes, *backingTrack);
        // The recorder comes first, so that it doesn't record what other tools add. The
        // backing track and metronome come last, so that no loop contains them.
        const std::vector<AudioTool*> audioTools{
            &takes->recorder(), &takes->player(), &looper, backingTrack.get(), &playHead, &metronome
        };
        processor->setPlayHead(&playHead);
        session = std::make_unique<AudioSession>(*processor, *settings, audioTools);

        std::vector<ToolPanel> panels;
        panels.push_back({TRANS("Record"), std::make_unique<RecordPanel>(*takes, *settings)});
        panels.push_back({TRANS("Practise"), std::move(practicePanel)});
        panels.push_back(
            {TRANS("Backing track"), std::make_unique<BackingTrackPanel>(*backingTrack)}
        );
        auto view = std::make_unique<StandaloneView>(*processor, *session, std::move(panels));
        if (!sessions->unfinishedTakes().empty()) {
            view->toggleTool(0); // The first panel asks what to do with them.
        }
        window = std::make_unique<MainWindow>(getApplicationName(), std::move(view));
    }

    void shutdown() override {
        // The window uses the session, and the session plays the processor and the tools.
        window.reset();
        session.reset();
        sessionTrack.reset(); // Saves the last changes to the open session.
        takes.reset();        // Finishes a recording, which needs the processor and settings.
        sessions.reset();
        backingTrack.reset();
        saveSound();
        processor.reset();
        settings.reset();
    }

private:
    std::unique_ptr<juce::Component> makePracticePanel() {
        return std::make_unique<PracticePanel>(PracticeServices{
            .metronome = metronome,
            .looper = looper,
            .settings = *settings,
            .rig = processor->rigController(),
            .history = processor->rigHistory(),
            .audition = processor->variationAudition(),
        });
    }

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
    Metronome metronome;
    MetronomePlayHead playHead{metronome};
    Looper looper{metronome};
    std::unique_ptr<SessionShelf> sessions;
    std::unique_ptr<TakeDesk> takes;
    std::unique_ptr<BackingTrackPlayer> backingTrack;
    std::unique_ptr<SessionTrack> sessionTrack;
    std::unique_ptr<AudioSession> session;
    std::unique_ptr<MainWindow> window;
};

} // namespace valtor::standalone

START_JUCE_APPLICATION(valtor::standalone::ValtorApplication)
