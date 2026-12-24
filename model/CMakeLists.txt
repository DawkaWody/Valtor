# Rig data and file formats. It must not depend on JUCE.
valtor_add_library(valtor_model
    history/RigHistory.cpp
    rig/DefaultRig.cpp
    rig/RigController.cpp
    rig/RigState.cpp)
target_link_libraries(valtor_model
    PUBLIC valtor_engine
    PRIVATE nlohmann_json::nlohmann_json)
