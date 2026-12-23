# The sound engine. It must not depend on JUCE.
valtor_add_library(valtor_engine
    analysis/PeakMeter.cpp
    core/RigPlayer.cpp
    core/SignalPath.cpp
    core/UnitSlot.cpp
    dsp/AllpassDiffuser.cpp
    dsp/Biquad.cpp
    dsp/DelayLine.cpp
    dsp/DelayTimeFade.cpp
    dsp/FeedbackDelayNetwork.cpp
    dsp/SmoothedValue.cpp
    units/UnitRegistry.cpp
    units/delay/DigitalDelayUnit.cpp
    units/dynamics/NoiseGateUnit.cpp
    units/eq/ParametricEqUnit.cpp
    units/reverb/RoomReverbUnit.cpp
    units/utility/LevelUnit.cpp)
