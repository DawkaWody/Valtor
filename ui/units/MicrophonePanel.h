#pragma once

#include "ui/units/ParameterEdits.h"
#include "ui/units/ParameterKnob.h"
#include "ui/units/SpeakerView.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <span>
#include <vector>

namespace valtor::ui {

/// The controls of a cabinet with movable microphones: a picture for placing
/// them, and one page of knobs for each microphone and one for the cabinet.
class MicrophonePanel final : public juce::Component {
public:
    enum class Page : std::uint8_t { microphone1, microphone2, cabinet };

    MicrophonePanel(
        ParameterEdits parameterEdits, const model::UnitInfo& unit, juce::Colour colour
    );

    /// True if a unit has the parameters this panel needs, and uses them. A
    /// user's file already contains its microphone.
    [[nodiscard]] static bool canShow(const model::UnitInfo& unit);

    void setValues(std::span<const float> values);

    /// Shows how modulators move the knobs.
    void setModulation(std::span<const model::KnobModulation> modulation);

    void showPage(Page newPage);

    [[nodiscard]] Page page() const { return shownPage; }

    [[nodiscard]] SpeakerView& speakerView() { return speaker; }

    void resized() override;

private:
    struct Knob {
        int index;
        std::unique_ptr<ParameterKnob> component;
    };

    /// Where one microphone's parameters are in the unit, and their controls.
    struct Microphone {
        int on = 0;
        int kind = 0;
        int position = 0;
        int distance = 0;
        int polarity = 0;
        juce::ToggleButton onButton;
        juce::ToggleButton polarityButton;
        juce::ComboBox kindMenu;
        /// Position and distance come first.
        std::vector<Knob> knobs;
    };

    void addMicrophone(int number, const model::UnitInfo& unit, juce::Colour colour);
    void addCabinetKnobs(const model::UnitInfo& unit, juce::Colour colour);
    [[nodiscard]] Knob makeKnob(int index, const juce::String& shortName, juce::Colour colour);
    void setUpSwitch(juce::ToggleButton& button, int index, const juce::String& text);
    void setUpKindMenu(juce::ComboBox& menu, int index);
    void connectSpeakerView();
    void layOutKnobs(const std::vector<Knob>& knobs, juce::Rectangle<int> area);

    [[nodiscard]] Microphone& microphone(int number) {
        return microphones.at(static_cast<std::size_t>(number));
    }

    ParameterEdits edits;
    SpeakerView speaker;
    std::array<juce::TextButton, 3> pageButtons;
    std::array<Microphone, SpeakerView::numMicrophones> microphones;
    std::vector<Knob> cabinetKnobs;
    int linedUp = 0;
    juce::ToggleButton linedUpButton;
    Page shownPage = Page::microphone1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MicrophonePanel)
};

} // namespace valtor::ui
