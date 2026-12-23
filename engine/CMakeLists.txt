# The sound engine. It must not depend on JUCE.
valtor_add_library(valtor_engine
    analysis/PeakMeter.cpp
    core/RigPlayer.cpp
    core/SignalPath.cpp
    core/UnitSlot.cpp
    dsp/Biquad.cpp
    dsp/SmoothedValue.cpp
    units/UnitRegistry.cpp
    units/dynamics/NoiseGateUnit.cpp
    units/eq/ParametricEqUnit.cpp
    units/utility/LevelUnit.cpp)
