#include "ui/units/CategoryStyle.h"

#include "ui/theme/Colours.h"

namespace valtor::ui {

CategoryStyle styleFor(engine::UnitCategory category) {
    using engine::UnitCategory;
    switch (category) {
    case UnitCategory::amp:
        return {TRANS("Amp"), colours::amp};
    case UnitCategory::cabinet:
        return {TRANS("Cabinet"), colours::cabinet};
    case UnitCategory::dynamics:
        return {TRANS("Dynamics"), colours::dynamics};
    case UnitCategory::drive:
        return {TRANS("Drive"), colours::drive};
    case UnitCategory::eq:
        return {TRANS("EQ"), colours::eq};
    case UnitCategory::modulation:
        return {TRANS("Modulation"), colours::modulation};
    case UnitCategory::delay:
        return {TRANS("Delay"), colours::delay};
    case UnitCategory::reverb:
        return {TRANS("Reverb"), colours::reverb};
    case UnitCategory::pitch:
        return {TRANS("Pitch"), colours::pitch};
    case UnitCategory::filter:
        return {TRANS("Filter"), colours::filter};
    case UnitCategory::utility:
        return {TRANS("Utility"), colours::utility};
    }
    jassertfalse;
    return {{}, colours::utility};
}

juce::String translated(std::string_view text) {
    return juce::translate(juce::String::fromUTF8(text.data(), static_cast<int>(text.size())));
}

} // namespace valtor::ui
