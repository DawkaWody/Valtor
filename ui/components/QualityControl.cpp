#include "ui/components/QualityControl.h"

#include "ui/theme/Colours.h"

namespace valtor::ui {

namespace {

constexpr int labelWidth = 56;
constexpr int playingWidth = 88;
constexpr int exportWidth = 144;
constexpr int gap = 4;
constexpr int sameAsPlayingId = 100;

juce::String nameOf(engine::Quality quality) {
    switch (quality) {
    case engine::Quality::eco:
        return TRANS("Eco");
    case engine::Quality::normal:
        return TRANS("Normal");
    case engine::Quality::high:
        return TRANS("High");
    }
    jassertfalse;
    return {};
}

/// Zero would mean that nothing is chosen.
int itemIdFor(engine::Quality quality) {
    return static_cast<int>(quality) + 1;
}

engine::Quality qualityFor(int itemId) {
    return static_cast<engine::Quality>(itemId - 1);
}

juce::String playingHint() {
    return TRANS(
               "Eco needs less processor time, but loud high notes sound rougher. "
               "High is the cleanest and needs the most."
           ) +
           "\n" + TRANS("This changes built-in amps and drives. Captures always play in full.") +
           "\n" + TRANS("It belongs to this computer, not to the preset or project.");
}

} // namespace

QualityControl::QualityControl(model::QualitySetting& qualitySetting, bool isInDaw)
    : setting(qualitySetting) {
    playingLabel.setText(TRANS("Quality"), juce::dontSendNotification);
    for (const auto quality : engine::allQualities) {
        playingChoice.addItem(nameOf(quality), itemIdFor(quality));
    }
    playingChoice.setTitle(TRANS("Quality"));
    playingChoice.setTooltip(playingHint());
    playingChoice.setHelpText(playingHint());
    playingChoice.onChange = [this] {
        showWhetherSaved(setting.chooseForPlaying(qualityFor(playingChoice.getSelectedId())));
    };

    exportLabel.setText(TRANS("Export"), juce::dontSendNotification);
    exportChoice.addItem(TRANS("Same as playing"), sameAsPlayingId);
    for (const auto quality : engine::allQualities) {
        exportChoice.addItem(nameOf(quality), itemIdFor(quality));
    }
    const auto exportHint =
        TRANS("The quality while your DAW exports, if the DAW says that it is exporting.");
    exportChoice.setTitle(TRANS("Export quality"));
    exportChoice.setTooltip(exportHint);
    exportChoice.setHelpText(exportHint);
    exportChoice.onChange = [this] {
        const int chosen = exportChoice.getSelectedId();
        showWhetherSaved(setting.chooseForExport(
            chosen == sameAsPlayingId ? std::nullopt : std::optional{qualityFor(chosen)}
        ));
    };

    addAndMakeVisible(playingLabel);
    addAndMakeVisible(playingChoice);
    addChildComponent(exportLabel);
    addChildComponent(exportChoice);
    exportLabel.setVisible(isInDaw);
    exportChoice.setVisible(isInDaw);
    update();
}

void QualityControl::update() {
    playingChoice.setSelectedId(itemIdFor(setting.forPlaying()), juce::dontSendNotification);
    const auto exporting = setting.forExport();
    exportChoice.setSelectedId(
        exporting ? itemIdFor(*exporting) : sameAsPlayingId, juce::dontSendNotification
    );
}

/// An unsaved choice still works until Valtor closes.
void QualityControl::showWhetherSaved(bool wasSaved) {
    playingLabel.setText(
        wasSaved ? TRANS("Quality") : TRANS("Not saved"), juce::dontSendNotification
    );
    playingLabel.setColour(juce::Label::textColourId, wasSaved ? colours::text : colours::warning);
}

int QualityControl::preferredWidth() const {
    const int playing = labelWidth + playingWidth;
    return exportChoice.isVisible() ? playing + gap + labelWidth + exportWidth : playing;
}

void QualityControl::resized() {
    auto area = getLocalBounds();
    playingLabel.setBounds(area.removeFromLeft(labelWidth));
    playingChoice.setBounds(area.removeFromLeft(playingWidth));
    area.removeFromLeft(gap);
    exportLabel.setBounds(area.removeFromLeft(labelWidth));
    exportChoice.setBounds(area.removeFromLeft(exportWidth));
}

} // namespace valtor::ui
