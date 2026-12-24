#include "ui/chain/UnitTile.h"

#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"

namespace valtor::ui {

namespace {

constexpr int padding = 8;
constexpr int meterWidth = 5;
constexpr int categoryHeight = 18;
constexpr int powerSize = 24;
constexpr int lowTileHeight = 70;
constexpr int lowTilePadding = 6;
constexpr int colourBarWidth = 3;
constexpr float lowTileFontSize = 13.0F;
constexpr float cornerSize = 6.0F;
constexpr float bypassedOpacity = 0.45F;
constexpr float nameFontSize = 15.0F;
constexpr float categoryFontSize = 12.0F;

} // namespace

UnitTile::UnitTile(const model::UnitInfo& unit)
    : id(unit.instanceId)
    , name(translated(unit.description->name))
    , categoryName(styleFor(unit.description->category).name)
    , colour(styleFor(unit.description->category).colour)
    , isBypassed(unit.isBypassed) {
    setTitle(name);
    setTooltip(translated(unit.description->soundHint));
    setWantsKeyboardFocus(true);

    powerButton.setTitle(name + " " + TRANS("on"));
    powerButton.setWantsKeyboardFocus(false); // Space on the tile does the same.
    powerButton.setToggleState(!isBypassed, juce::dontSendNotification);
    powerButton.onClick = [this] {
        if (onBypassToggled) {
            onBypassToggled();
        }
    };
    meter.setInterceptsMouseClicks(false, false);
    addChildComponent(powerButton);
    powerButton.setVisible(!unit.isPathMix);
    addAndMakeVisible(meter);
}

void UnitTile::setSelected(bool shouldBeSelected) {
    if (isSelected != shouldBeSelected) {
        isSelected = shouldBeSelected;
        repaint();
    }
}

void UnitTile::setBypassed(bool shouldBeBypassed) {
    if (isBypassed != shouldBeBypassed) {
        isBypassed = shouldBeBypassed;
        powerButton.setToggleState(!isBypassed, juce::dontSendNotification);
        repaint();
    }
}

void UnitTile::paint(juce::Graphics& graphics) {
    const auto bounds = getLocalBounds().toFloat().reduced(1.0F);
    graphics.setColour(colours::panel);
    graphics.fillRoundedRectangle(bounds, cornerSize);
    graphics.setColour(isSelected ? colour : colours::outline);
    graphics.drawRoundedRectangle(bounds, cornerSize, isSelected ? 2.0F : 1.0F);

    const float opacity = isBypassed ? bypassedOpacity : 1.0F;
    if (isLow()) {
        auto nameArea = getLocalBounds().reduced(lowTilePadding);
        graphics.setColour(colour.withMultipliedAlpha(opacity));
        graphics.fillRect(1, lowTilePadding, colourBarWidth, nameArea.getHeight());
        nameArea.removeFromRight(meterWidth + padding / 2);
        nameArea.setLeft(
            powerButton.isVisible() ? powerButton.getRight() : colourBarWidth + padding
        );
        graphics.setColour(colours::text.withMultipliedAlpha(opacity));
        graphics.setFont(lowTileFontSize);
        // Two lines are easier to read than one with squeezed letters.
        graphics.drawFittedText(name, nameArea, juce::Justification::centredLeft, 2, 1.0F);
        return;
    }
    auto area = getLocalBounds().reduced(padding);
    area.removeFromRight(meterWidth + padding / 2);
    auto topRow = area.removeFromTop(powerSize);
    topRow.removeFromLeft(powerSize);
    graphics.setColour(colour.withMultipliedAlpha(opacity));
    graphics.setFont(categoryFontSize);
    graphics.drawText(
        categoryName,
        topRow.withSizeKeepingCentre(topRow.getWidth(), categoryHeight),
        juce::Justification::centredLeft
    );
    graphics.setColour(colours::text.withMultipliedAlpha(opacity));
    graphics.setFont(nameFontSize);
    graphics.drawFittedText(name, area, juce::Justification::centredLeft, 3);
}

bool UnitTile::isLow() const {
    return getHeight() < lowTileHeight;
}

void UnitTile::resized() {
    if (isLow()) {
        auto lowArea = getLocalBounds().reduced(lowTilePadding);
        meter.setBounds(lowArea.removeFromRight(meterWidth));
        powerButton.setBounds(
            lowArea.removeFromLeft(powerSize).withSizeKeepingCentre(powerSize, powerSize)
        );
        return;
    }
    auto area = getLocalBounds().reduced(padding);
    meter.setBounds(area.removeFromRight(meterWidth));
    powerButton.setBounds(area.removeFromTop(powerSize).removeFromLeft(powerSize));
}

void UnitTile::mouseDown(const juce::MouseEvent& /*event*/) {
    if (onSelected) {
        onSelected();
    }
}

void UnitTile::mouseDrag(const juce::MouseEvent& event) {
    if (event.mouseWasDraggedSinceMouseDown() && onDragged) {
        onDragged(event.getEventRelativeTo(getParentComponent()).getPosition());
    }
}

void UnitTile::mouseUp(const juce::MouseEvent& event) {
    if (event.mouseWasDraggedSinceMouseDown() && onDropped) {
        onDropped(event.getEventRelativeTo(getParentComponent()).getPosition());
    }
}

void UnitTile::focusGained(FocusChangeType cause) {
    if (cause == focusChangedByTabKey && onSelected) {
        onSelected();
    }
}

} // namespace valtor::ui
