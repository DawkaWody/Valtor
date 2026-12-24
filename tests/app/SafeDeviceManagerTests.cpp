#include "standalone/audio/SafeDeviceManager.h"

#include <catch2/catch_test_macros.hpp>

#if JUCE_WINDOWS

TEST_CASE("The noisy low latency mode is not offered on Windows", "[app][audio]") {
    valtor::standalone::SafeDeviceManager devices;
    juce::OwnedArray<juce::AudioIODeviceType> types;
    devices.createAudioDeviceTypes(types);

    juce::StringArray names;
    for (const auto* type : types) {
        names.add(type->getTypeName());
    }

    CHECK(names.contains("Windows Audio"));
    CHECK(names.contains("Windows Audio (Exclusive Mode)"));
    CHECK_FALSE(names.contains("Windows Audio (Low Latency Mode)"));
}

#endif
