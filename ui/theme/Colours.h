#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/// The only place where interface colours are defined.
namespace valtor::ui::colours {

inline const juce::Colour background{0xff1b1d21};
inline const juce::Colour panel{0xff272a30};
inline const juce::Colour outline{0xff3a3e46};
inline const juce::Colour text{0xffeceef2};
inline const juce::Colour quietText{0xffa4a9b3};
inline const juce::Colour accent{0xfff2a33a};
inline const juce::Colour warning{0xffe5534b};
inline const juce::Colour meterNormal{0xff58c08a};
inline const juce::Colour meterClipping{0xffe5534b};

// One colour per kind of unit, bright enough to read on the panel colour.
inline const juce::Colour amp{0xfff2a33a};
inline const juce::Colour cabinet{0xffc98f5a};
inline const juce::Colour dynamics{0xff6fb7e9};
inline const juce::Colour drive{0xffe8694f};
inline const juce::Colour eq{0xffd9d267};
inline const juce::Colour modulation{0xff9d8bf0};
inline const juce::Colour delay{0xff4fc3b5};
inline const juce::Colour reverb{0xff5f93f2};
inline const juce::Colour pitch{0xffe07ab8};
inline const juce::Colour filter{0xff8fce5f};
inline const juce::Colour utility{0xffa4a9b3};

} // namespace valtor::ui::colours
