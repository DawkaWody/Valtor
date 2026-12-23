#include "ui/chain/ChainStrip.h"

#include "engine/units/UnitRegistry.h"
#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"

#include <algorithm>
#include <map>

namespace valtor::ui {

namespace {

constexpr int tileWidth = 124;
constexpr int gap = 8;
constexpr int tilePitch = tileWidth + gap;
constexpr int addButtonWidth = 40;
constexpr int scrollBarThickness = 8;
constexpr float markerWidth = 3.0F;

} // namespace

void ChainStrip::Row::setMarker(std::optional<int> x) {
    if (markerX != x) {
        markerX = x;
        repaint();
    }
}

void ChainStrip::Row::paintOverChildren(juce::Graphics& graphics) {
    if (markerX) {
        graphics.setColour(colours::accent);
        graphics.fillRoundedRectangle(
            static_cast<float>(*markerX) - markerWidth / 2.0F,
            0.0F,
            markerWidth,
            static_cast<float>(getHeight()),
            markerWidth / 2.0F
        );
    }
}

ChainStrip::ChainStrip(model::RigController& rigController)
    : rig(rigController) {
    viewport.setViewedComponent(&row, false);
    viewport.setScrollBarsShown(false, true);
    viewport.setScrollBarThickness(scrollBarThickness);
    addButton.setTitle(TRANS("Add amp or effect"));
    addButton.setTooltip(TRANS("Add an amp or effect after the selected one"));
    addButton.onClick = [this] { showAddMenu(); };
    addAndMakeVisible(viewport);
    addAndMakeVisible(addButton);
    refresh();
}

void ChainStrip::refresh() {
    tiles.clear();
    for (const auto& unit : rig.units()) {
        addTile(unit);
    }
    resized();

    // If the selected unit is gone, its neighbour takes over.
    const int index = indexOf(selected);
    selectIndex(index >= 0 ? index : selectedIndex);
}

void ChainStrip::addTile(const model::UnitInfo& unit) {
    auto tile = std::make_unique<UnitTile>(unit);
    tile->onSelected = [this, id = unit.instanceId] { select(id); };
    tile->onBypassToggled = [this, id = unit.instanceId] { toggleBypass(id); };
    tile->onDragged = [this](int x) {
        row.setMarker(juce::jmax(2, gapAt(x) * tilePitch - gap / 2));
    };
    tile->onDropped = [this, id = unit.instanceId](int x) { drop(id, x); };
    row.addAndMakeVisible(*tile);
    tiles.push_back(std::move(tile));
}

void ChainStrip::updateTiles() {
    for (const auto& unit : rig.units()) {
        if (const int index = indexOf(unit.instanceId); index >= 0) {
            auto& tile = *tiles[static_cast<std::size_t>(index)];
            tile.setBypassed(unit.isBypassed);
            tile.updateMeter(rig.takePeak(unit.instanceId));
        }
    }
}

void ChainStrip::select(std::optional<model::InstanceId> id) {
    selected = id;
    selectedIndex = juce::jmax(0, indexOf(id));
    for (const auto& tile : tiles) {
        tile->setSelected(tile->instanceId() == id);
    }
    if (onSelectionChanged) {
        onSelectionChanged();
    }
}

void ChainStrip::selectIndex(int index) {
    if (tiles.empty()) {
        select(std::nullopt);
        return;
    }
    const auto safeIndex = juce::jlimit(0, static_cast<int>(tiles.size()) - 1, index);
    const auto& tile = *tiles[static_cast<std::size_t>(safeIndex)];
    select(tile.instanceId());

    // Scroll just far enough to show the whole tile.
    int viewX = viewport.getViewPositionX();
    viewX = juce::jmax(viewX, tile.getRight() - viewport.getMaximumVisibleWidth());
    viewX = juce::jmin(viewX, tile.getX());
    viewport.setViewPosition(viewX, 0);
}

void ChainStrip::toggleBypass(model::InstanceId id) {
    for (const auto& unit : rig.units()) {
        if (unit.instanceId != id) {
            continue;
        }
        rig.setBypassed(id, !unit.isBypassed);
        tiles[static_cast<std::size_t>(indexOf(id))]->setBypassed(!unit.isBypassed);
        select(id);
        notifyEdited();
    }
}

void ChainStrip::removeSelected() {
    if (selected) {
        rig.removeUnit(*selected);
        refresh();
        notifyEdited();
    }
}

void ChainStrip::showAddMenu() {
    std::map<engine::UnitCategory, juce::PopupMenu> categories;
    const auto descriptions = engine::allUnitDescriptions();
    for (const auto* description : descriptions) {
        categories[description->category].addItem(
            translated(description->name), [this, id = description->id] { addUnit(id); }
        );
    }
    juce::PopupMenu menu;
    for (const auto& [category, units] : categories) {
        menu.addSubMenu(styleFor(category).name, units);
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(addButton).withDeletionCheck(*this)
    );
}

void ChainStrip::addUnit(std::string_view unitId) {
    const int position = tiles.empty() ? 0 : indexOf(selected) + 1;
    if (const auto id = rig.addUnit(unitId, position)) {
        selected = id;
        refresh();
        notifyEdited();
    }
}

void ChainStrip::drop(model::InstanceId id, int x) {
    row.setMarker(std::nullopt);
    const int from = indexOf(id);
    const int target = gapAt(x);
    // Taking the unit out moves everything after it one place to the left.
    const int position = target > from ? target - 1 : target;
    if (position == from) {
        return;
    }
    rig.moveUnit(id, position);
    notifyEdited();
}

void ChainStrip::notifyEdited() const {
    if (onEdited) {
        onEdited();
    }
}

int ChainStrip::indexOf(std::optional<model::InstanceId> id) const {
    const auto match =
        std::ranges::find_if(tiles, [id](const auto& tile) { return tile->instanceId() == id; });
    return match == tiles.end() ? -1 : static_cast<int>(match - tiles.begin());
}

int ChainStrip::gapAt(int x) const {
    return juce::jlimit(0, static_cast<int>(tiles.size()), (x + tilePitch / 2) / tilePitch);
}

bool ChainStrip::keyPressed(const juce::KeyPress& key) {
    if (!selected) {
        return false;
    }
    const int index = indexOf(selected);
    const bool isLeft = key.isKeyCode(juce::KeyPress::leftKey);
    if (isLeft || key.isKeyCode(juce::KeyPress::rightKey)) {
        const int target = isLeft ? index - 1 : index + 1;
        if (key.getModifiers().isCommandDown()) {
            if (target >= 0) {
                rig.moveUnit(*selected, target);
                refresh();
                notifyEdited();
            }
        } else {
            selectIndex(target);
        }
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::spaceKey)) {
        toggleBypass(*selected);
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::deleteKey) || key.isKeyCode(juce::KeyPress::backspaceKey)) {
        removeSelected();
        return true;
    }
    return false;
}

void ChainStrip::paint(juce::Graphics& graphics) {
    // The signal line behind the tiles.
    graphics.setColour(colours::outline);
    graphics.fillRect(0, viewport.getBounds().getCentreY() - 1, getWidth(), 2);
}

void ChainStrip::resized() {
    auto area = getLocalBounds();
    addButton.setBounds(
        area.removeFromRight(addButtonWidth).withSizeKeepingCentre(addButtonWidth, addButtonWidth)
    );
    area.removeFromRight(gap);
    viewport.setBounds(area);
    const int width = static_cast<int>(tiles.size()) * tilePitch;
    row.setSize(width, area.getHeight() - scrollBarThickness - 2);
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        tiles[i]->setBounds(static_cast<int>(i) * tilePitch, 0, tileWidth, row.getHeight());
    }
}

} // namespace valtor::ui
