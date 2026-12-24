#include "standalone/audio/SafeDeviceManager.h"

namespace valtor::standalone {

void SafeDeviceManager::createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types) {
    AudioDeviceManager::createAudioDeviceTypes(types);
    // Played loud distorted noise on a Behringer UCG102 (December 2026). The
    // cause is unknown. Exclusive mode reaches a low delay without it.
    for (int i = types.size(); --i >= 0;) {
        if (types[i]->getTypeName() == "Windows Audio (Low Latency Mode)") {
            types.remove(i);
        }
    }
}

} // namespace valtor::standalone
