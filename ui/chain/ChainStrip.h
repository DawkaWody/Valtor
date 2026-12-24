#pragma once

#include "model/rig/RigController.h"
#include "ui/chain/UnitTile.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace valtor::ui {

/// The rig from left to right. Units are added, selected and moved here.
///
/// Keyboard: left and right select, with Ctrl they move the unit, space
/// switches it on or off, and delete removes it.
class ChainStrip final : public juce::Component {
public:
    explicit ChainStrip(model::RigController& rigController);

    /// Shows the rig as it is now and keeps the selection where possible.
    void refresh();

    /// Updates levels and bypass lights. Call it regularly.
    void updateTiles();

    /// Puts a new unit after the selected one and selects it.
    void addUnit(std::string_view unitId);

    [[nodiscard]] std::optional<model::InstanceId> selectedUnit() const { return selected; }

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

    std::function<void()> onSelectionChanged;
    std::function<void()> onEdited;
    /// Called when the user presses the button for adding a unit.
    std::function<void()> onAddRequested;

private:
    /// Holds the tiles and draws the marker that shows where a unit will land.
    class Row final : public juce::Component {
    public:
        void setMarker(std::optional<int> x);
        void paintOverChildren(juce::Graphics& graphics) override;

    private:
        std::optional<int> markerX;
    };

    void addTile(const model::UnitInfo& unit);
    void select(std::optional<model::InstanceId> id);
    void selectIndex(int index);
    void toggleBypass(model::InstanceId id);
    void removeSelected();
    void drop(model::InstanceId id, int x);
    void notifyEdited() const;
    [[nodiscard]] int indexOf(std::optional<model::InstanceId> id) const;
    /// The gap between tiles nearest to x, from 0 to the number of tiles.
    [[nodiscard]] int gapAt(int x) const;

    model::RigController& rig;
    std::optional<model::InstanceId> selected;
    int selectedIndex = 0;
    juce::Viewport viewport;
    Row row;
    std::vector<std::unique_ptr<UnitTile>> tiles;
    juce::TextButton addButton{"+"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChainStrip)
};

} // namespace valtor::ui
