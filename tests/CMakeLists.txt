include(Catch)

# Engine and model tests. They link no JUCE, which proves the separation.
add_executable(valtor_unit_tests
    support/AllocationGuard.cpp
    unit/engine/AnalogChorusUnitTests.cpp
    unit/engine/BiquadTests.cpp
    unit/engine/ParameterPositionTests.cpp
    unit/engine/CaptureFileTests.cpp
    unit/engine/CleanBoostUnitTests.cpp
    unit/engine/ColdClipperTests.cpp
    unit/engine/ConvolverTests.cpp
    unit/engine/DecibelsTests.cpp
    unit/engine/DelayLineTests.cpp
    unit/engine/DigitalDelayUnitTests.cpp
    unit/engine/DotProductTests.cpp
    unit/engine/FeedbackDiodeClipperTests.cpp
    unit/engine/FourStagePhaserUnitTests.cpp
    unit/engine/HardClipDistortionUnitTests.cpp
    unit/engine/ImpulseResponseTests.cpp
    unit/engine/LevelUnitTests.cpp
    unit/engine/LowFrequencyOscillatorTests.cpp
    unit/engine/MicrophoneTests.cpp
    unit/engine/MidPushOverdriveUnitTests.cpp
    unit/engine/ModernHighGainAmpUnitTests.cpp
    unit/engine/ModulatorBankTests.cpp
    unit/engine/ModulatorShapesTests.cpp
    unit/engine/MusicalNoteTests.cpp
    unit/engine/NeuralCaptureUnitTests.cpp
    unit/engine/NoiseGateUnitTests.cpp
    unit/engine/OpenBackCabinetUnitTests.cpp
    unit/engine/OpAmpGainStageTests.cpp
    unit/engine/OpticalTremoloUnitTests.cpp
    unit/engine/OversamplerTests.cpp
    unit/engine/ParametricEqUnitTests.cpp
    unit/engine/PathMixUnitTests.cpp
    unit/engine/PeakMeterTests.cpp
    unit/engine/PedalCompressorUnitTests.cpp
    unit/engine/PitchDetectorTests.cpp
    unit/engine/PitchTimeStretcherTests.cpp
    unit/engine/PowerAmpTests.cpp
    unit/engine/QualityTests.cpp
    unit/engine/RateConverterTests.cpp
    unit/engine/RigChainTests.cpp
    unit/engine/RigPlayerTests.cpp
    unit/engine/RoomReverbUnitTests.cpp
    unit/engine/RoundFuzzUnitTests.cpp
    unit/engine/RoutingTests.cpp
    unit/engine/SampleTapTests.cpp
    unit/engine/SignalPathTests.cpp
    unit/engine/SmoothedValueTests.cpp
    unit/engine/SparklingCleanAmpUnitTests.cpp
    unit/engine/ToneStackTests.cpp
    unit/engine/TransistorPairFuzzTests.cpp
    unit/engine/TriodeStageTests.cpp
    unit/engine/UnitContractTests.cpp
    unit/engine/UnitSlotTests.cpp
    unit/engine/WavReaderTests.cpp
    unit/model/AutomationTests.cpp
    unit/model/BrowserItemTests.cpp
    unit/model/DefaultRigTests.cpp
    unit/model/DelayTempoTests.cpp
    unit/model/FavouritesTests.cpp
    unit/model/ModulatorFormatTests.cpp
    unit/model/ModulatorTests.cpp
    unit/model/PresetLibraryTests.cpp
    unit/model/PresetLoudnessTests.cpp
    unit/model/PresetTests.cpp
    unit/model/QualitySettingTests.cpp
    unit/model/RigControllerTests.cpp
    unit/model/TextFileTests.cpp
    unit/model/RigHistoryTests.cpp
    unit/model/RigStateTests.cpp
    unit/model/SceneTests.cpp
    unit/model/SessionFolderTests.cpp
    unit/model/SessionTests.cpp
    unit/model/SplitTests.cpp
    unit/practice/LooperTests.cpp
    unit/practice/MetronomeTests.cpp
    unit/practice/NoteDetectorTests.cpp
    unit/practice/StartCueTests.cpp
    unit/practice/TapTempoTests.cpp
    ../standalone/practice/LoopMemory.cpp
    ../standalone/practice/Looper.cpp
    ../standalone/practice/Metronome.cpp
    ../standalone/practice/NoteDetector.cpp
    ../standalone/practice/RecentAudio.cpp
    ../standalone/practice/StartCue.cpp
    ../standalone/practice/TapTempo.cpp
    ../standalone/practice/TempoGrid.cpp
    unit/support/AllocationGuardTests.cpp)
target_compile_options(valtor_unit_tests PRIVATE ${VALTOR_STRICT_OPTIONS})
target_link_libraries(valtor_unit_tests PRIVATE
    valtor_engine valtor_model nlohmann_json::nlohmann_json Catch2::Catch2WithMain)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Lets AllocationGuard also see memory that libraries take without using new.
    target_link_options(valtor_unit_tests PRIVATE
        -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=aligned_alloc,--wrap=posix_memalign)
    target_compile_definitions(valtor_unit_tests PRIVATE VALTOR_COUNT_MALLOC)
endif()
catch_discover_tests(valtor_unit_tests DISCOVERY_MODE PRE_TEST)

if(NOT VALTOR_BUILD_APP)
    return()
endif()

# Tests of the plugin processor and interface, which need JUCE.
juce_add_console_app(valtor_app_tests)
valtor_add_strict_sources(valtor_app_tests
    support/AllocationGuard.cpp
    app/AudioToolChainTests.cpp
    app/AutomationTests.cpp
    app/BackingTrackPanelTests.cpp
    app/BackingTrackPlayerTests.cpp
    app/BackingTrackTuningTests.cpp
    app/BrowserViewTests.cpp
    app/ChainStripTests.cpp
    ../standalone/LiveOutputHelp.cpp
    ../standalone/SettingsFile.cpp
    ../standalone/audio/AudioToolChain.cpp
    ../standalone/audio/SafeDeviceManager.cpp
    ../standalone/audio/SafePlayback.cpp
    ../standalone/recorder/AudioFifo.cpp
    ../standalone/recorder/RecordPanel.cpp
    ../standalone/recorder/SessionDetails.cpp
    ../standalone/recorder/SessionShelf.cpp
    ../standalone/recorder/SessionTrack.cpp
    ../standalone/recorder/TakeControls.cpp
    ../standalone/recorder/TakeDesk.cpp
    ../standalone/recorder/TakeExporter.cpp
    ../standalone/recorder/TakePlayer.cpp
    ../standalone/recorder/TakeReader.cpp
    ../standalone/recorder/TakeRecorder.cpp
    ../standalone/recorder/TakeWriter.cpp
    ../standalone/practice/BackingTrack.cpp
    ../standalone/practice/BackingTrackPanel.cpp
    ../standalone/practice/BackingTrackPlayer.cpp
    ../standalone/practice/StretchedReader.cpp
    ../standalone/practice/TrackDecoder.cpp
    ../standalone/practice/TrackPlayback.cpp
    ../standalone/practice/TrackPositionBar.cpp
    ../standalone/practice/TrackReader.cpp
    app/LiveOutputHelpTests.cpp
    app/Main.cpp
    app/RecordPanelTests.cpp
    app/SessionShelfTests.cpp
    app/SessionTrackTests.cpp
    app/TakeDeskTests.cpp
    app/TakeExporterTests.cpp
    app/TakePlayerTests.cpp
    app/TakeRecorderTests.cpp
    app/MicrophonePanelTests.cpp
    app/ModulatorPanelTests.cpp
    app/ModulatorTempoTests.cpp
    app/PracticePanelTests.cpp
    ../standalone/practice/BeatLights.cpp
    ../standalone/practice/LetterKeys.cpp
    ../standalone/practice/LoopMemory.cpp
    ../standalone/practice/Looper.cpp
    ../standalone/practice/Metronome.cpp
    ../standalone/practice/MetronomePlayHead.cpp
    ../standalone/practice/NoteDetector.cpp
    ../standalone/practice/PracticePanel.cpp
    ../standalone/practice/RecentAudio.cpp
    ../standalone/practice/StartChoice.cpp
    ../standalone/practice/StartCue.cpp
    ../standalone/practice/TapTempo.cpp
    ../standalone/practice/TempoGrid.cpp
    app/SafeDeviceManagerTests.cpp
    app/SceneTests.cpp
    app/SafePlaybackTests.cpp
    app/QualityTests.cpp
    app/RigUndoTests.cpp
    app/SettingsFileTests.cpp
    app/TrackDecoderTests.cpp
    app/TrackReaderTests.cpp
    app/TunerViewTests.cpp
    app/UnitEditorTests.cpp
    app/ValtorEditorTests.cpp
    app/ValtorProcessorTests.cpp)
# Sends failed JUCE assertions to the logger in app/Main.cpp, in release builds too.
target_compile_definitions(valtor_app_tests PRIVATE JUCE_LOG_ASSERTIONS=1)
target_link_libraries(valtor_app_tests PRIVATE
    valtor_plugin_core
    juce::juce_audio_utils
    nlohmann_json::nlohmann_json
    Catch2::Catch2)
catch_discover_tests(valtor_app_tests DISCOVERY_MODE PRE_TEST)
