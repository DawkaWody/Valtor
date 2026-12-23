# The sound engine. It must not depend on JUCE.
valtor_add_library(valtor_engine
    amp/PowerAmp.cpp
    amp/ToneStack.cpp
    amp/TriodeCurve.cpp
    amp/TriodeStage.cpp
    analysis/PeakMeter.cpp
    core/RigPlayer.cpp
    core/SignalPath.cpp
    core/UnitSlot.cpp
    dsp/Biquad.cpp
    dsp/FeedbackDiodeClipper.cpp
    dsp/Oversampler.cpp
    dsp/SmoothedValue.cpp
    units/UnitRegistry.cpp
    units/amp/SparklingCleanAmpUnit.cpp
    units/drive/MidPushOverdriveUnit.cpp
    units/utility/LevelUnit.cpp)
