# The sound engine. It must not depend on JUCE.
valtor_add_library(valtor_engine
    analysis/PeakMeter.cpp
    core/SignalPath.cpp
    dsp/SmoothedValue.cpp
    units/UnitRegistry.cpp
    units/utility/LevelUnit.cpp)
