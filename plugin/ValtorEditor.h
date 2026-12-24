#pragma once

#include "plugin/ValtorProcessor.h"
#include "ui/MainView.h"
#include "ui/theme/ValtorLookAndFeel.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace valtor::plugin {

/// The resizable window content shown by a DAW or the standalone app.
class ValtorEditor final : public juce::AudioProcessorEditor {
public:
    explicit ValtorEditor(ValtorProcessor& valtorProcessor);
    ~ValtorEditor() override;

    void resized() override;

    /// Lets the window pass on keys that were pressed outside this editor.
    bool keyPressed(const juce::KeyPress& key) override;

private:
    ui::ValtorLookAndFeel lookAndFeel;
    ui::MainView view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ValtorEditor)
};

} // namespace valtor::plugin
