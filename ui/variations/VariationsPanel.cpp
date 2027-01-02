#include "ui/variations/VariationsPanel.h"

#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"
#include "ui/variations/VariationText.h"

#include <utility>

namespace valtor::ui {

namespace {

constexpr int padding = 10;
constexpr int gap = 8;
constexpr int rowHeight = 28;
constexpr int reachLabelWidth = 128;
constexpr int reachWidth = 190;
constexpr int reachTextWidth = 48;
constexpr int suggestWidth = 90;
constexpr int originalWidth = 90;
constexpr int variationWidth = 56;
constexpr int keepWidth = 110;
constexpr int descriptionHeight = 54;
constexpr int lockLabelHeight = 20;
constexpr int lockHeight = 26;
constexpr int tickWidth = 32;
constexpr float textSize = 14.0F;
constexpr float cornerSize = 8.0F;

// In percent of a knob's whole turn.
constexpr double smallestReach = 5.0;
constexpr double largestReach = 50.0;
constexpr double normalReach = 20.0;

juce::String textFor(model::VariationProblem problem) {
    switch (problem) {
    case model::VariationProblem::none:
        return TRANS("Choose a number to hear a variation, and keep the one you like.");
    case model::VariationProblem::rigIsSilent:
        return TRANS("The rig makes no sound at the moment, so there is nothing to vary.");
    case model::VariationProblem::nothingToChange:
        return TRANS("There is nothing to change. Every unit is off or left alone.");
    case model::VariationProblem::foundFewer:
        return TRANS(
            "Not enough variations were found. Let the knobs move further or leave "
            "fewer units alone."
        );
    }
    return {};
}

} // namespace

VariationsPanel::VariationsPanel(
    model::RigController& rigController, model::VariationAudition& variationAudition
)
    : rig(rigController)
    , audition(variationAudition)
    , nextSeed(static_cast<std::uint64_t>(juce::Random::getSystemRandom().nextInt64())) {
    setTitle(TRANS("Variations"));
    setFocusContainerType(FocusContainerType::focusContainer);
    setUpLimits();
    setUpListening();
    description.setFont(juce::FontOptions{textSize});
    description.setJustificationType(juce::Justification::topLeft);
    description.setMinimumHorizontalScale(1.0F); // Breaks lines instead of squeezing them.
    addAndMakeVisible(description);
    lockLabel.setText(TRANS("Leave these units alone:"), juce::dontSendNotification);
    addAndMakeVisible(lockLabel);
    lockView.setViewedComponent(&lockArea, false);
    lockView.setScrollBarsShown(true, false);
    addAndMakeVisible(lockView);
    forgetSuggestions(TRANS("Suggest makes a few variations of the sound that plays."));
}

VariationsPanel::~VariationsPanel() {
    audition.stop();
}

void VariationsPanel::setUpLimits() {
    reachLabel.setText(TRANS("Knobs move up to"), juce::dontSendNotification);
    reach.setTitle(TRANS("How far knobs may move"));
    reach.setRange(smallestReach, largestReach, 1.0);
    reach.setValue(normalReach, juce::dontSendNotification);
    reach.setDoubleClickReturnValue(true, normalReach);
    reach.setTextValueSuffix(" %");
    reach.setTextBoxStyle(juce::Slider::TextBoxRight, false, reachTextWidth, rowHeight);
    switchButton.setButtonText(TRANS("Switch effects on or off"));
    suggestButton.setButtonText(TRANS("Suggest"));
    suggestButton.onClick = [this] { suggest(); };
    addAndMakeVisible(reachLabel);
    addAndMakeVisible(reach);
    addAndMakeVisible(switchButton);
    addAndMakeVisible(suggestButton);
}

void VariationsPanel::setUpListening() {
    const auto setUp = [this](juce::TextButton& button) {
        button.setTriggeredOnMouseDown(true); // Sooner than on release.
        button.setColour(juce::TextButton::buttonOnColourId, colours::accent);
        button.setColour(juce::TextButton::textColourOnId, colours::background);
        addAndMakeVisible(button);
    };
    originalButton.setButtonText(TRANS("Original"));
    originalButton.onClick = [this] { listenTo(std::nullopt); };
    setUp(originalButton);
    for (std::size_t i = 0; i < numSuggestions; ++i) {
        auto& button = variationButtons[i];
        const juce::String number{static_cast<int>(i) + 1};
        button.setButtonText(number);
        button.setTitle(TRANS("Variation") + " " + number);
        button.onClick = [this, i] { listenTo(i); };
        setUp(button);
    }
    keepButton.setButtonText(TRANS("Keep this"));
    keepButton.onClick = [this] { keep(); };
    addAndMakeVisible(keepButton);
}

void VariationsPanel::close() {
    worker.cancel();
    forgetSuggestions(TRANS("Suggest makes a few variations of the sound that plays."));
}

void VariationsPanel::suggest() {
    forgetSuggestions(TRANS("Trying out changes..."));
    worker.start({
        .rig = audition.original(),
        .inputLevelDb = inputLevelDb ? inputLevelDb() : 0.0F,
        .limits =
            {
                .reach = static_cast<float>(reach.getValue() / 100.0),
                .maySwitch = switchButton.getToggleState(),
                .lockedUnits = lockedUnits,
            },
        .seed = nextSeed++,
        .count = static_cast<int>(numSuggestions),
    });
    updateButtons();
}

void VariationsPanel::listenTo(std::optional<std::size_t> variation) {
    if (!variation) {
        audition.stop();
        playing.reset();
        description.setText(textFor(suggestions.problem), juce::dontSendNotification);
    } else if (*variation < suggestions.variations.size()) {
        playing = variation;
        const auto& chosen = suggestions.variations[*variation];
        audition.listenTo(chosen);
        description.setText(ui::textFor(chosen, rig.units()), juce::dontSendNotification);
    }
    updateButtons();
}

void VariationsPanel::keep() {
    if (!playing || !audition.scene()) {
        return;
    }
    audition.keep();
    forgetSuggestions(TRANS("Kept. Undo brings the earlier sound back."));
    if (onKept) {
        onKept();
    }
}

void VariationsPanel::setLocked(model::InstanceId unit, bool shouldBeLocked) {
    if (shouldBeLocked) {
        lockedUnits.insert(unit);
    } else {
        lockedUnits.erase(unit);
    }
}

void VariationsPanel::update() {
    if (auto result = worker.takeResult()) {
        showResult(std::move(*result));
    }
    if (!suggestions.variations.empty() && !suggestions.fits(audition.original())) {
        forgetSuggestions(TRANS("The rig or scene has changed. Suggest makes new variations."));
    }
    if (playing && !audition.scene()) { // Something else brought the original back.
        listenTo(std::nullopt);
    }
    if (rig.structureRevision() != shownRevision) {
        showLocks();
    }
}

void VariationsPanel::showResult(model::VariationSet result) {
    suggestions = std::move(result);
    description.setText(textFor(suggestions.problem), juce::dontSendNotification);
    updateButtons();
}

void VariationsPanel::forgetSuggestions(const juce::String& message) {
    audition.stop();
    playing.reset();
    suggestions = {};
    description.setText(message, juce::dontSendNotification);
    updateButtons();
}

void VariationsPanel::updateButtons() {
    suggestButton.setEnabled(!worker.isWorking());
    originalButton.setToggleState(!playing, juce::dontSendNotification);
    for (std::size_t i = 0; i < numSuggestions; ++i) {
        variationButtons[i].setEnabled(i < suggestions.variations.size());
        variationButtons[i].setToggleState(playing == i, juce::dontSendNotification);
    }
    keepButton.setEnabled(playing.has_value());
}

void VariationsPanel::showLocks() {
    shownRevision = rig.structureRevision();
    lockButtons.clear();
    std::set<model::InstanceId> existing;
    for (const auto& unit : rig.units()) {
        if (unit.isPathMix) {
            continue;
        }
        const auto id = unit.instanceId;
        existing.insert(id);
        auto button = std::make_unique<juce::ToggleButton>(translated(unit.description->name));
        button->setToggleState(lockedUnits.contains(id), juce::dontSendNotification);
        button->onClick = [this, id, source = button.get()] {
            setLocked(id, source->getToggleState());
        };
        lockArea.addAndMakeVisible(*button);
        lockButtons.push_back(std::move(button));
    }
    std::erase_if(lockedUnits, [&existing](model::InstanceId id) {
        return !existing.contains(id);
    });
    placeLocks();
}

void VariationsPanel::placeLocks() {
    const int width = lockView.getMaximumVisibleWidth();
    const juce::Font font{juce::FontOptions{textSize}};
    juce::Point<int> position;
    for (const auto& button : lockButtons) {
        const auto textWidth =
            juce::GlyphArrangement::getStringWidthInt(font, button->getButtonText());
        const int buttonWidth = juce::jmin(width, tickWidth + textWidth + gap);
        if (position.x > 0 && position.x + buttonWidth > width) {
            position = {0, position.y + lockHeight};
        }
        button->setBounds(position.x, position.y, buttonWidth, lockHeight);
        position.x += buttonWidth + gap;
    }
    lockArea.setSize(width, position.y + lockHeight);
}

bool VariationsPanel::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::escapeKey) {
        if (onCloseRequested) {
            onCloseRequested();
        }
        return true;
    }
    // The original comes before the first variation.
    const auto position = playing ? *playing + 1 : 0;
    if (key == juce::KeyPress::rightKey && position < suggestions.variations.size()) {
        listenTo(position);
        return true;
    }
    if (key == juce::KeyPress::leftKey && position > 0) {
        listenTo(position == 1 ? std::nullopt : std::optional{position - 2});
        return true;
    }
    return false;
}

void VariationsPanel::paint(juce::Graphics& graphics) {
    graphics.setColour(colours::panel);
    graphics.fillRoundedRectangle(getLocalBounds().toFloat(), cornerSize);
}

void VariationsPanel::resized() {
    auto area = getLocalBounds().reduced(padding);
    auto limits = area.removeFromTop(rowHeight);
    suggestButton.setBounds(limits.removeFromRight(suggestWidth));
    limits.removeFromRight(gap);
    reachLabel.setBounds(limits.removeFromLeft(reachLabelWidth));
    reach.setBounds(limits.removeFromLeft(reachWidth));
    limits.removeFromLeft(gap);
    switchButton.setBounds(limits);
    area.removeFromTop(gap);

    auto listening = area.removeFromTop(rowHeight);
    originalButton.setBounds(listening.removeFromLeft(originalWidth));
    for (auto& button : variationButtons) {
        listening.removeFromLeft(gap);
        button.setBounds(listening.removeFromLeft(variationWidth));
    }
    keepButton.setBounds(listening.removeFromRight(keepWidth));
    area.removeFromTop(gap);

    description.setBounds(area.removeFromTop(descriptionHeight));
    lockLabel.setBounds(area.removeFromTop(lockLabelHeight));
    lockView.setBounds(area);
    placeLocks();
}

} // namespace valtor::ui
