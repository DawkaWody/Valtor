#pragma once

#include "engine/core/UnitDescription.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace valtor::plugin {

/// One of the fixed automation slots that a DAW sees. It takes the name and
/// values of whatever it is assigned to.
class AutomationParameter final : public juce::AudioParameterFloat {
public:
    /// What the slot controls. Without a parameter it is an on/off switch.
    struct Target {
        juce::String name;
        const engine::ParameterDescription* parameter = nullptr;

        bool operator==(const Target&) const = default;
    };

    explicit AutomationParameter(int slot);

    [[nodiscard]] static juce::String idFor(int slot);

    /// Returns true if the target changed. Nothing means the slot is free.
    bool setTarget(const std::optional<Target>& newTarget);

    [[nodiscard]] juce::String getName(int maximumLength) const override;
    [[nodiscard]] juce::String getText(float position, int maximumLength) const override;
    [[nodiscard]] float getValueForText(const juce::String& text) const override;

private:
    [[nodiscard]] std::optional<Target> currentTarget() const;

    juce::String freeName;
    juce::CriticalSection lock; // DAWs may ask for names on any thread except audio.
    std::optional<Target> target;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AutomationParameter)
};

} // namespace valtor::plugin
