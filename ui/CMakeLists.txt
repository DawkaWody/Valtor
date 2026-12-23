# Interface shared by the plugin and the standalone app.
valtor_add_library(valtor_ui
    MainView.cpp
    components/LevelMeter.cpp
    theme/ValtorLookAndFeel.cpp)
target_link_libraries(valtor_ui PUBLIC valtor_engine valtor_model)
valtor_use_juce_headers(valtor_ui juce::juce_audio_processors juce::juce_gui_basics)
