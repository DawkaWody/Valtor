# The processor and editor, shared by the plugin, the standalone app and tests.
valtor_add_library(valtor_plugin_core
    AutomationParameter.cpp
    HostAutomation.cpp
    UserDataFolder.cpp
    ValtorEditor.cpp
    ValtorProcessor.cpp)
target_link_libraries(valtor_plugin_core PUBLIC valtor_engine valtor_model valtor_ui)
valtor_use_juce_headers(valtor_plugin_core juce::juce_audio_processors)

set(valtor_plugin_formats VST3)
if(UNIX)
    list(APPEND valtor_plugin_formats LV2)
endif()

# The codes and the LV2 URI identify Valtor in DAW projects. Never change them
# after the first release.
juce_add_plugin(ValtorPlugin
    PRODUCT_NAME "Valtor"
    COMPANY_NAME "Valtor"
    BUNDLE_ID "org.valtor.plugin"
    PLUGIN_MANUFACTURER_CODE Vltr
    PLUGIN_CODE Vlt1
    LV2URI "urn:valtor:valtor"
    FORMATS ${valtor_plugin_formats}
    VST3_CATEGORIES Fx
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_SYNTH FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

valtor_add_strict_sources(ValtorPlugin PluginEntry.cpp)
target_link_libraries(ValtorPlugin PRIVATE
    valtor_plugin_core
    juce::juce_audio_processors
    juce::juce_recommended_config_flags)
