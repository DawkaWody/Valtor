# Interface shared by the plugin and the standalone app.
valtor_add_library(valtor_ui
    MainView.cpp
    browser/BrowserView.cpp
    browser/SaveAmpPanel.cpp
    browser/SavePresetPanel.cpp
    chain/ChainLayout.cpp
    chain/ChainStrip.cpp
    chain/UnitTile.cpp
    components/LevelControl.cpp
    components/LevelMeter.cpp
    components/QualityControl.cpp
    components/TunerView.cpp
    modulators/ModulatorControls.cpp
    modulators/ModulatorPanel.cpp
    modulators/ModulatorStyle.cpp
    modulators/StepLevels.cpp
    modulators/TargetList.cpp
    scenes/SceneBar.cpp
    theme/ValtorLookAndFeel.cpp
    units/CategoryStyle.cpp
    units/ControlPages.cpp
    units/FileTexts.cpp
    units/KnobMenu.cpp
    units/MicrophonePanel.cpp
    units/ParameterChoice.cpp
    units/ParameterEdits.cpp
    units/ParameterKnob.cpp
    units/SpeakerView.cpp
    units/UnitEditor.cpp
    variations/VariationText.cpp
    variations/VariationWorker.cpp
    variations/VariationsPanel.cpp)
target_link_libraries(valtor_ui PUBLIC valtor_engine valtor_model)
valtor_use_juce_headers(valtor_ui juce::juce_audio_processors juce::juce_gui_basics)
