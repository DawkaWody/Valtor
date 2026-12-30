#include "standalone/practice/StartChoice.h"

#include <algorithm>
#include <array>

namespace valtor::standalone {

namespace {

/// A count-in has its number of bars plus one, because zero would mean that nothing is
/// chosen.
constexpr int startAtOnceId = 1;
constexpr int startOnFirstNoteId = 100;
constexpr std::array countInBars{1, 2, 4};

bool isStartId(int id) {
    return id == startAtOnceId || id == startOnFirstNoteId ||
           std::ranges::any_of(countInBars, [id](int bars) { return id == startAtOnceId + bars; });
}

} // namespace

StartChoice::StartChoice(
    StartCue& startCue, juce::PropertiesFile& settingsFile, const char* settingKey
)
    : cue(startCue)
    , settings(settingsFile)
    , key(settingKey) {
    addItem(TRANS("At once"), startAtOnceId);
    for (const int bars : countInBars) {
        const auto unit = bars == 1 ? TRANS("bar count-in") : TRANS("bars count-in");
        addItem(juce::String{bars} + " " + unit, startAtOnceId + bars);
    }
    addItem(TRANS("On the first note"), startOnFirstNoteId);
    setTooltip(TRANS("When recording begins after you press Record"));
    const int saved = settings.getIntValue(key, startAtOnceId);
    setSelectedId(isStartId(saved) ? saved : startAtOnceId, juce::dontSendNotification);
    onChange = [this] {
        settings.setValue(key, getSelectedId());
        apply();
    };
    apply();
}

bool StartChoice::isOnFirstNote() const {
    return getSelectedId() == startOnFirstNoteId;
}

void StartChoice::apply() {
    if (isOnFirstNote()) {
        cue.setStartOnFirstNote();
    } else {
        cue.setCountInBars(getSelectedId() - startAtOnceId);
    }
}

} // namespace valtor::standalone
