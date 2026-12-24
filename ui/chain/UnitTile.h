#pragma once

#include "model/rig/RigController.h"
#include "ui/components/LevelMeter.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace valtor::ui {

/// One unit in the chain strip. Click to select it, drag to move it. A low tile
/// leaves out the category.
class UnitTile final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit UnitTile(const model::UnitInfo& unit);

    [[nodiscard]] model::InstanceId instanceId() const { return id; }

    void setSelected(bool shouldBeSelected);
    void setBypassed(bool shouldBeBypassed);

    void updateMeter(float peakGain) { meter.update(peakGain); }

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void focusGained(FocusChangeType cause) override;

    std::function<void()> onSelected;
    std::function<void()> onBypassToggled;
    /// Position of the mouse in the parent component.
    std::function<void(juce::Point<int> position)> onDragged;
    std::function<void(juce::Point<int> position)> onDropped;

private:
    [[nodiscard]] bool isLow() const;

    model::InstanceId id;
    juce::String name;
    juce::String categoryName;
    juce::Colour colour;
    bool isSelected = false;
    bool isBypassed;
    juce::ToggleButton powerButton;
    LevelMeter meter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UnitTile)
};

} // namespace valtor::ui
