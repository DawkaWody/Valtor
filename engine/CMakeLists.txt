# The sound engine. It must not depend on JUCE.
valtor_add_library(valtor_engine
    amp/AmpCircuit.cpp
    amp/CleanPreamp.cpp
    amp/ColdClipper.cpp
    amp/CrunchPreamp.cpp
    amp/HighGainPreamp.cpp
    amp/OutputTransformer.cpp
    amp/PowerAmp.cpp
    amp/ShelvingToneStack.cpp
    amp/ToneControls.cpp
    amp/ToneStack.cpp
    amp/TriodeCurve.cpp
    amp/TriodeStage.cpp
    analysis/MusicalNote.cpp
    analysis/PeakMeter.cpp
    analysis/PitchDetector.cpp
    analysis/SampleTap.cpp
    cab/ImpulseResponse.cpp
    cab/MicrophoneModel.cpp
    cab/MicrophonePair.cpp
    cab/WavReader.cpp
    core/RigChain.cpp
    core/RigPlayer.cpp
    core/SignalPath.cpp
    core/UnitSlot.cpp
    dsp/AlignmentDelay.cpp
    dsp/AllpassDiffuser.cpp
    dsp/Biquad.cpp
    dsp/Convolver.cpp
    dsp/DelayLine.cpp
    dsp/DelayTimeFade.cpp
    dsp/DiodeSwitch.cpp
    dsp/DotProduct.cpp
    dsp/FeedbackDelayNetwork.cpp
    dsp/FeedbackDiodeClipper.cpp
    dsp/OpAmpGainStage.cpp
    dsp/Oversampler.cpp
    dsp/PitchTimeStretcher.cpp
    dsp/RateConverter.cpp
    dsp/SmoothedValue.cpp
    dsp/TransistorPairFuzz.cpp
    modulators/EnvelopeFollower.cpp
    modulators/ModulatorBank.cpp
    modulators/ModulatorDescription.cpp
    modulators/ModulatorShapes.cpp
    neural/CaptureFile.cpp
    neural/CapturePlayer.cpp
    neural/NetworkShape.cpp
    neural/NeuralModel.cpp
    units/UnitRegistry.cpp
    units/amp/CustomAmpUnit.cpp
    units/amp/ModernHighGainAmpUnit.cpp
    units/amp/NeuralCaptureUnit.cpp
    units/amp/SparklingCleanAmpUnit.cpp
    units/amp/TubeAmpUnit.cpp
    units/cabinet/OpenBackCabinetUnit.cpp
    units/delay/DigitalDelayUnit.cpp
    units/drive/CleanBoostUnit.cpp
    units/drive/HardClipDistortionUnit.cpp
    units/drive/MidPushOverdriveUnit.cpp
    units/drive/RoundFuzzUnit.cpp
    units/dynamics/NoiseGateUnit.cpp
    units/dynamics/PedalCompressorUnit.cpp
    units/eq/ParametricEqUnit.cpp
    units/modulation/AnalogChorusUnit.cpp
    units/modulation/FourStagePhaserUnit.cpp
    units/modulation/OpticalTremoloUnit.cpp
    units/reverb/RoomReverbUnit.cpp
    units/utility/LevelUnit.cpp
    units/utility/PathMixUnit.cpp)
target_link_libraries(valtor_engine PRIVATE
    neural_amp_modeler_core nlohmann_json::nlohmann_json valtor_signalsmith)

# This one small loop dominates the load of a cabinet. Without optimisation it
# takes half a processor core, so a debug build could not play in real time.
# Visual Studio cannot combine optimisation with the runtime checks of its debug
# builds.
if(NOT MSVC)
    set_source_files_properties(dsp/DotProduct.cpp PROPERTIES COMPILE_OPTIONS "-O3")
endif()

# This file contains all code of Signalsmith Stretch, which is also far too slow
# without optimisation. Visual Studio needs an option for that many templates, and
# reports a few warnings only while it generates code, where it no longer knows that
# they belong to a library.
if(MSVC)
    set_source_files_properties(dsp/PitchTimeStretcher.cpp PROPERTIES
        COMPILE_OPTIONS "/bigobj;/wd4701;/wd4702;/wd4703;/wd4723;/wd4724")
else()
    set_source_files_properties(dsp/PitchTimeStretcher.cpp PROPERTIES COMPILE_OPTIONS "-O3")
endif()
