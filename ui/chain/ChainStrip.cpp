#include "ui/chain/ChainStrip.h"

#include "ui/theme/Colours.h"

#include <algorithm>

namespace valtor::ui {

namespace {

constexpr int gap = 8;
constexpr int buttonWidth = 48;
constexpr int scrollBarThickness = 8;
constexpr int scrollBarSpace = scrollBarThickness + 2;

std::optional<Direction> directionOf(const juce::KeyPress& key) {
    if (key.isKeyCode(juce::KeyPress::leftKey)) {
        return Direction::left;
    }
    if (key.isKeyCode(juce::KeyPress::rightKey)) {
        return Direction::right;
    }
    if (key.isKeyCode(juce::KeyPress::upKey)) {
        return Direction::up;
    }
    if (key.isKeyCode(juce::KeyPress::downKey)) {
        return Direction::down;
    }
    return std::nullopt;
}

} // namespace

void ChainStrip::Row::setLines(std::vector<juce::Rectangle<int>> newLines) {
    lines = std::move(newLines);
    repaint();
}

void ChainStrip::Row::setMarker(std::optional<juce::Rectangle<int>> newMarker) {
    if (marker != newMarker) {
        marker = newMarker;
        repaint();
    }
}

void ChainStrip::Row::paint(juce::Graphics& graphics) {
    graphics.setColour(colours::outline);
    for (const auto& line : lines) {
        graphics.fillRect(line);
    }
}

void ChainStrip::Row::paintOverChildren(juce::Graphics& graphics) {
    if (marker) {
        graphics.setColour(colours::accent);
        graphics.fillRect(*marker);
    }
}

ChainStrip::ChainStrip(model::RigController& rigController)
    : rig(rigController) {
    viewport.setViewedComponent(&row, false);
    viewport.setScrollBarsShown(false, true);
    viewport.setScrollBarThickness(scrollBarThickness);
    addButton.setTitle(TRANS("Add amp or effect"));
    addButton.setTooltip(TRANS("Add an amp or effect after the selected one"));
    addButton.onClick = [this] {
        if (onAddRequested) {
            onAddRequested();
        }
    };
    addAndMakeVisible(viewport);
    splitButton.setButtonText(TRANS("Split"));
    splitButton.setTitle(TRANS("Split into two paths"));
    splitButton.setTooltip(TRANS("Split the chain into two parallel paths at the selected unit"));
    splitButton.onClick = [this] { addSplit(); };
    addAndMakeVisible(addButton);
    addAndMakeVisible(splitButton);
    refresh();
}

void ChainStrip::refresh() {
    tiles.clear();
    shownRig = rig.layout();
    forEachUnit(shownRig, [this](const model::UnitInfo& unit) { addTile(unit); });
    resized();

    // If the selected unit is gone, its neighbour takes over.
    const int index = indexOf(selected);
    selectIndex(index >= 0 ? index : selectedIndex);
}

void ChainStrip::addTile(const model::UnitInfo& unit) {
    auto tile = std::make_unique<UnitTile>(unit);
    tile->onSelected = [this, id = unit.instanceId] { select(id); };
    tile->onBypassToggled = [this, id = unit.instanceId] { toggleBypass(id); };
    if (!unit.isPathMix) {
        tile->onDragged = [this](juce::Point<int> position) {
            row.setMarker(layout.gapAt(position).marker);
        };
        tile->onDropped = [this, id = unit.instanceId](juce::Point<int> position) {
            drop(id, position);
        };
    }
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
    updateSplitButton();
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
        if (unit.instanceId != id || unit.isPathMix) {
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

void ChainStrip::addSplit() {
    if (const auto secondPath = rig.addSplit(selected)) {
        selected = secondPath;
        refresh();
        notifyEdited();
    }
}

void ChainStrip::updateSplitButton() {
    const auto place = selected ? placeOf(*selected) : std::nullopt;
    const bool isOnPath = selected && (!place || place->path);
    splitButton.setEnabled(!isOnPath); // A path can't split again.
}

std::optional<engine::Place> ChainStrip::placeOf(model::InstanceId id) const {
    return shownRig.placeOf([id](const model::UnitInfo& unit) { return unit.instanceId == id; });
}

engine::Place ChainStrip::placeAfterSelected() const {
    if (!selected) {
        return {};
    }
    if (auto place = placeOf(*selected)) {
        ++place->index;
        return *place;
    }
    for (std::size_t split = 0; split < shownRig.splits.size(); ++split) {
        const auto& paths = shownRig.splits[split].paths;
        for (std::size_t path = 0; path < paths.size(); ++path) {
            if (paths[path].mix.instanceId == selected) {
                return {
                    static_cast<int>(paths[path].units.size()),
                    static_cast<int>(split),
                    static_cast<int>(path),
                };
            }
        }
    }
    return {};
}

void ChainStrip::addUnit(std::string_view unitId) {
    showAdded(rig.addUnit(unitId, placeAfterSelected()));
}

void ChainStrip::addUnit(const model::UnitState& state) {
    showAdded(rig.addUnit(state, placeAfterSelected()));
}

void ChainStrip::showAdded(std::optional<model::InstanceId> id) {
    if (id) {
        selected = id;
        refresh();
        notifyEdited();
    }
}

void ChainStrip::drop(model::InstanceId id, juce::Point<int> position) {
    row.setMarker(std::nullopt);
    const auto from = placeOf(id);
    if (!from) {
        return;
    }
    auto target = layout.gapAt(position).place;
    if (target.isInSameSeriesAs(*from) && target.index > from->index) {
        --target.index; // Taking the unit out moves everything after it.
    }
    if (target != *from) {
        rig.moveUnit(id, target);
        notifyEdited();
    }
}

void ChainStrip::moveSelected(Direction direction) {
    const auto from = selected ? placeOf(*selected) : std::nullopt;
    const auto target = from ? placeTowards(shownRig, *from, direction) : std::nullopt;
    if (target) {
        rig.moveUnit(*selected, *target);
        refresh();
        notifyEdited();
    }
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

bool ChainStrip::keyPressed(const juce::KeyPress& key) {
    if (!selected) {
        return false;
    }
    if (const auto direction = directionOf(key)) {
        if (key.getModifiers().isCommandDown()) {
            moveSelected(*direction);
        } else if (const auto next = layout.neighbour(*selected, *direction)) {
            selectIndex(indexOf(next));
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
    // The signal line continues from the last tile to the edge.
    const int y = viewport.getY() + row.getHeight() / 2;
    graphics.setColour(colours::outline);
    graphics.fillRect(viewport.getRight(), y - 1, getWidth() - viewport.getRight(), 2);
}

void ChainStrip::resized() {
    auto area = getLocalBounds();
    auto buttons = area.removeFromRight(buttonWidth).withTrimmedBottom(scrollBarSpace);
    addButton.setBounds(buttons.removeFromTop((buttons.getHeight() - gap) / 2));
    buttons.removeFromTop(gap);
    splitButton.setBounds(buttons);
    area.removeFromRight(gap);
    viewport.setBounds(area);

    layout = ChainLayout{shownRig, area.withTrimmedBottom(scrollBarSpace)};
    row.setSize(juce::jmax(area.getWidth(), layout.width()), area.getHeight() - scrollBarSpace);
    row.setLines(layout.lines());
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        tiles[i]->setBounds(layout.tiles()[i].bounds);
    }
}

} // namespace valtor::ui
