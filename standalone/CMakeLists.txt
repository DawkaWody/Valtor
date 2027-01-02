juce_add_gui_app(ValtorApp
    PRODUCT_NAME "Valtor"
    COMPANY_NAME "Valtor"
    BUNDLE_ID "org.valtor.app"
    MICROPHONE_PERMISSION_ENABLED TRUE)

valtor_add_strict_sources(ValtorApp
    AudioSettingsView.cpp
    LiveOutputHelp.cpp
    MainWindow.cpp
    SettingsFile.cpp
    StandaloneView.cpp
    ValtorApplication.cpp
    audio/AudioSession.cpp
    audio/AudioToolChain.cpp
    audio/SafeDeviceManager.cpp
    audio/SafePlayback.cpp
    practice/BackingTrack.cpp
    practice/BackingTrackPanel.cpp
    practice/BackingTrackPlayer.cpp
    practice/BeatLights.cpp
    practice/LetterKeys.cpp
    practice/LoopMemory.cpp
    practice/Looper.cpp
    practice/Metronome.cpp
    practice/MetronomePlayHead.cpp
    practice/NoteDetector.cpp
    practice/PracticePanel.cpp
    practice/RecentAudio.cpp
    practice/StartChoice.cpp
    practice/StartCue.cpp
    practice/TapTempo.cpp
    practice/TempoGrid.cpp
    practice/StretchedReader.cpp
    practice/TrackDecoder.cpp
    practice/TrackPlayback.cpp
    practice/TrackPositionBar.cpp
    practice/TrackReader.cpp
    recorder/AudioFifo.cpp
    recorder/RecordPanel.cpp
    recorder/SessionDetails.cpp
    recorder/SessionShelf.cpp
    recorder/SessionTrack.cpp
    recorder/TakeControls.cpp
    recorder/TakeDesk.cpp
    recorder/TakeExporter.cpp
    recorder/TakePlayer.cpp
    recorder/TakeReader.cpp
    recorder/TakeRecorder.cpp
    recorder/TakeWriter.cpp)
target_compile_definitions(ValtorApp PRIVATE
    VALTOR_VERSION="${PROJECT_VERSION}"
    # The name of Valtor's ports in JACK and PipeWire. The help for live output
    # mentions it.
    JUCE_JACK_CLIENT_NAME="Valtor")
target_link_libraries(ValtorApp PRIVATE
    valtor_plugin_core
    juce::juce_audio_utils
    juce::juce_recommended_config_flags)
