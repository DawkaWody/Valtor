# Rig data and file formats. It must not depend on JUCE.
valtor_add_library(valtor_model
    history/RigHistory.cpp
    library/BrowserItem.cpp
    library/BuiltInPresets.cpp
    library/Favourites.cpp
    library/Preset.cpp
    library/PresetLibrary.cpp
    library/TextFile.cpp
    rig/DefaultRig.cpp
    rig/DelayTempo.cpp
    rig/RigController.cpp
    rig/RigState.cpp
    rig/SceneList.cpp
    rig/SlotSettings.cpp
    rig/UnitStateJson.cpp
    session/Session.cpp
    session/SessionFolder.cpp
    settings/QualitySetting.cpp
    variations/ControlRole.cpp
    variations/LevelMatcher.cpp
    variations/MovableControl.cpp
    variations/SoundPrint.cpp
    variations/SoundProbe.cpp
    variations/TestRiff.cpp
    variations/Variation.cpp
    variations/VariationAudition.cpp
    variations/VariationMaker.cpp)
target_link_libraries(valtor_model
    PUBLIC valtor_engine
    PRIVATE nlohmann_json::nlohmann_json)
