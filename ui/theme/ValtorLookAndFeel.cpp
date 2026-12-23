#include "ui/theme/ValtorLookAndFeel.h"

#include "ui/theme/Colours.h"

namespace valtor::ui {

ValtorLookAndFeel::ValtorLookAndFeel()
    : LookAndFeel_V4(
          ColourScheme{
              colours::background,
              colours::panel,
              colours::panel,
              colours::outline,
              colours::text,
              colours::accent,
              colours::background,
              colours::accent,
              colours::text,
          }
      ) {
    setColour(juce::Slider::rotarySliderFillColourId, colours::accent);
    setColour(juce::Slider::rotarySliderOutlineColourId, colours::outline);
    setColour(juce::Slider::thumbColourId, colours::text);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

} // namespace valtor::ui
