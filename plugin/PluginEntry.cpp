#include "plugin/ValtorProcessor.h"

/// Called by JUCE when a DAW loads the plugin. JUCE takes ownership.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new valtor::plugin::ValtorProcessor();
}
