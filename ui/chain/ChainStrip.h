#pragma once

#include "model/rig/RigController.h"
#include "ui/chain/ChainLayout.h"
#include "ui/chain/UnitTile.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace valtor::ui {

/// The rig from left to right, with the paths of a split above each other. Units
/// are added, selected and moved here.
///
/// Keyboard: the arrow keys select, with Ctrl they move the unit, also into and
/// out of paths. Space switches it on or off, and delete removes it.
class ChainStrip final : public juce::Component {
public:
    explicit ChainStrip(model::RigController& rigController);

    /// Shows the rig as it is now and keeps the selection where possible.
    void refresh();

    /// Updates levels and bypass lights. Call it regularly.
    void updateTiles();

    /// Splits the chain around the selected unit and selects the new path, so that
    /// the next unit goes there.
    void addSplit();

    /// Puts a new unit after the selected one, or at the end of the selected path,
    /// and selects it.
    void addUnit(std::string_view unitId);

    /// The same for a unit with saved settings.
    void addUnit(const model::UnitState& state);

    /// Selects a unit and scrolls to it.
    void showUnit(model::InstanceId id) { selectIndex(indexOf(id)); }

    [[nodiscard]] std::optional<model::InstanceId> selectedUnit() const { return selected; }

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

    std::function<void()> onSelectionChanged;
    std::function<void()> onEdited;
    /// Called when the user presses the button for adding a unit.
    std::function<void()> onAddRequested;

private:
    /// Holds the tiles. Draws the signal lines behind them and the marker that
    /// shows where a unit will land.
    class Row final : public juce::Component {
    public:
        void setLines(std::vector<juce::Rectangle<int>> newLines);
        void setMarker(std::optional<juce::Rectangle<int>> newMarker);
        void paint(juce::Graphics& graphics) override;
        void paintOverChildren(juce::Graphics& graphics) override;

    private:
        std::vector<juce::Rectangle<int>> lines;
        std::optional<juce::Rectangle<int>> marker;
    };

    void showAdded(std::optional<model::InstanceId> id);
    void addTile(const model::UnitInfo& unit);
    void select(std::optional<model::InstanceId> id);
    void selectIndex(int index);
    void toggleBypass(model::InstanceId id);
    void removeSelected();
    void drop(model::InstanceId id, juce::Point<int> position);
    void moveSelected(Direction direction);
    void updateSplitButton();
    [[nodiscard]] std::optional<engine::Place> placeOf(model::InstanceId id) const;
    [[nodiscard]] engine::Place placeAfterSelected() const;
    void notifyEdited() const;
    [[nodiscard]] int indexOf(std::optional<model::InstanceId> id) const;

    model::RigController& rig;
    engine::Routing<model::UnitInfo> shownRig;
    ChainLayout layout;
    std::optional<model::InstanceId> selected;
    int selectedIndex = 0;
    juce::Viewport viewport;
    Row row;
    std::vector<std::unique_ptr<UnitTile>> tiles;
    juce::TextButton addButton{"+"};
    juce::TextButton splitButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChainStrip)
};

} // namespace valtor::ui
