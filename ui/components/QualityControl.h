#pragma once

#include "model/settings/QualitySetting.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::ui {

/// Chooses the quality for playing and, in a DAW, for exporting.
class QualityControl final : public juce::Component {
public:
    QualityControl(model::QualitySetting& qualitySetting, bool isInDaw);

    /// Follows a choice made in another copy of Valtor.
    void update();

    void resized() override;

    [[nodiscard]] int preferredWidth() const;

private:
    void showWhetherSaved(bool wasSaved);

    model::QualitySetting& setting;
    juce::Label playingLabel;
    juce::ComboBox playingChoice;
    juce::Label exportLabel;
    juce::ComboBox exportChoice;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(QualityControl)
};

} // namespace valtor::ui
