#include "ui/browser/BrowserView.h"

#include "engine/units/UnitRegistry.h"
#include "model/library/TextFile.h"
#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"

#include <algorithm>
#include <array>

namespace valtor::ui {

namespace {

constexpr int padding = 12;
constexpr int gap = 8;
constexpr int rowHeight = 26;
constexpr int controlHeight = 28;
constexpr int hintHeight = 40;
constexpr int pageButtonWidth = 80;
constexpr int menuWidth = 130;
constexpr int favouritesWidth = 110;
constexpr float cornerSize = 8.0F;
constexpr float itemFontSize = 15.0F;
constexpr float headingFontSize = 13.0F;
constexpr int allItemsId = 1;
/// Starts the keys of saved amps, also in the favourites.
constexpr std::string_view ampKeyPrefix = "amp/";

std::string keyOf(const model::AmpEntry& entry) {
    return std::string{ampKeyPrefix} + entry.key();
}

juce::String fromUtf8(const std::string& text) {
    return juce::String::fromUTF8(text.c_str());
}

std::filesystem::path toPath(const juce::File& file) {
    const auto text = file.getFullPathName().toStdString();
    return std::u8string{text.begin(), text.end()};
}

/// The chosen entry, or empty if the menu shows everything.
std::string chosenIn(const juce::ComboBox& menu) {
    return menu.getSelectedId() <= allItemsId ? std::string{} : menu.getText().toStdString();
}

/// Refills a menu and keeps the choice if it still exists.
void fill(juce::ComboBox& menu, const juce::String& allText, const juce::StringArray& entries) {
    const auto previous = menu.getText();
    menu.clear(juce::dontSendNotification);
    menu.addItem(allText, allItemsId);
    menu.addItemList(entries, allItemsId + 1);
    const int index = entries.indexOf(previous);
    menu.setSelectedId(index < 0 ? allItemsId : allItemsId + 1 + index, juce::dontSendNotification);
}

} // namespace

BrowserView::BrowserView(
    model::RigController& rigController, const std::filesystem::path& libraryFolder
)
    : rig(rigController)
    , library(libraryFolder / "presets")
    , ampLibrary(libraryFolder / "amps")
    , favourites(libraryFolder / "favourites.json")
    , savePanel(library)
    , ampPanel(ampLibrary) {
    setUpControls();
    setUpAmpPanel();
    showPage(Page::units);
}

BrowserView::~BrowserView() {
    list.setModel(nullptr);
}

void BrowserView::setUpControls() {
    unitsButton.setButtonText(TRANS("Units"));
    unitsButton.onClick = [this] { showPage(Page::units); };
    presetsButton.setButtonText(TRANS("Presets"));
    presetsButton.onClick = [this] { showPage(Page::presets); };
    searchField.setTitle(TRANS("Search"));
    searchField.setTextToShowWhenEmpty(TRANS("Search"), colours::quietText);
    searchField.onTextChange = [this] { updateRows(); };
    searchField.onReturnKey = [this] { useSelected(); };
    groupMenu.setTitle(TRANS("Type or folder"));
    groupMenu.onChange = [this] { updateRows(); };
    tagMenu.setTitle(TRANS("Tag"));
    tagMenu.onChange = [this] { updateRows(); };
    favouritesOnly.setButtonText(TRANS("Favourites"));
    favouritesOnly.onClick = [this] { updateRows(); };

    list.setTitle(TRANS("Results"));
    list.setModel(this);
    list.setRowHeight(rowHeight);
    list.setColour(juce::ListBox::backgroundColourId, colours::background);

    useButton.onClick = [this] { useSelected(); };
    favouriteButton.onClick = [this] { toggleFavourite(); };
    saveButton.setButtonText(TRANS("Save rig..."));
    saveButton.onClick = [this] { showSavePanel(true); };
    renameButton.setButtonText(TRANS("Rename..."));
    renameButton.onClick = [this] { renameSelected(); };
    removeButton.onClick = [this] { removeSelected(); };
    importButton.setButtonText(TRANS("Import..."));
    importButton.onClick = [this] { importPreset(); };
    exportButton.setButtonText(TRANS("Export..."));
    exportButton.onClick = [this] { exportSelected(); };

    savePanel.currentUnits = [this] { return rig.state(); };
    savePanel.onSaved = [this] { showPage(Page::presets); };
    savePanel.onCancelled = [this] { showSavePanel(false); };

    for (juce::Component* child : std::initializer_list<juce::Component*>{
             &unitsButton,
             &presetsButton,
             &searchField,
             &groupMenu,
             &tagMenu,
             &favouritesOnly,
             &list,
             &hint,
             &useButton,
             &favouriteButton,
             &saveButton,
             &importButton,
             &exportButton,
             &renameButton,
             &removeButton,
         }) {
        addAndMakeVisible(child);
    }
    addChildComponent(savePanel);
}

void BrowserView::setUpAmpPanel() {
    ampPanel.onSaved = [this](const std::string& name) {
        // A renamed amp stays a favourite.
        const auto* old = isSavingFromRig ? nullptr : selectedAmp();
        const auto newKey = std::string{ampKeyPrefix} + ampLibrary.keyFor(name);
        const bool keepsFavourite =
            old != nullptr && keyOf(*old) != newKey && favourites.contains(keyOf(*old));
        if (keepsFavourite && favourites.toggle(keyOf(*old)) && !favourites.contains(newKey)) {
            static_cast<void>(favourites.toggle(newKey));
        }
        searchField.clear();
        showPage(Page::units);
        selectName(name);
    };
    ampPanel.onCancelled = [this] {
        showForm(nullptr);
        if (isSavingFromRig && onAmpSavingCancelled) {
            onAmpSavingCancelled();
        }
    };
    addChildComponent(ampPanel);
}

void BrowserView::showPage(Page newPage) {
    shownPage = newPage;
    const bool isPresets = newPage == Page::presets;
    unitsButton.setToggleState(!isPresets, juce::dontSendNotification);
    presetsButton.setToggleState(isPresets, juce::dontSendNotification);
    useButton.setButtonText(isPresets ? TRANS("Load") : TRANS("Add to rig"));

    items.clear();
    presets.clear();
    amps.clear();
    if (isPresets) {
        readPresets();
    } else {
        readUnits();
        readAmps();
        std::ranges::stable_sort(items, {}, &model::BrowserItem::group);
    }
    fillFilterMenus();
    updateRows();
    showSavePanel(false);
}

void BrowserView::search(const juce::String& text) {
    searchField.setText(text, juce::dontSendNotification);
    updateRows();
}

void BrowserView::readUnits() {
    for (const auto* unit : engine::allUnitDescriptions()) {
        model::BrowserItem item{
            .key = "unit/" + std::string{unit->id},
            .name = translated(unit->name).toStdString(),
            .group = styleFor(unit->category).name.toStdString(),
            .hint =
                (translated(unit->soundHint) + "\n" + translated(unit->circuitHint)).toStdString(),
            .tags = {},
        };
        for (const auto tag : unit->tags) {
            item.tags.push_back(translated(tag).toStdString());
        }
        items.push_back(std::move(item));
    }
}

void BrowserView::readAmps() {
    amps = ampLibrary.amps();
    for (const auto& entry : amps) {
        juce::String builtFrom;
        for (const auto* unit : engine::allUnitDescriptions()) {
            if (unit->id == entry.amp.unitId) {
                builtFrom = translated(unit->name);
            }
        }
        items.push_back({
            .key = keyOf(entry),
            .name = entry.amp.name,
            .group = TRANS("My amps").toStdString(),
            .hint = (TRANS("Saved from:") + " " + builtFrom).toStdString(),
            .tags = {},
        });
    }
}

void BrowserView::readPresets() {
    presets = library.presets();
    for (const auto& entry : presets) {
        juce::StringArray tags;
        for (const auto& tag : entry.preset.tags) {
            tags.add(fromUtf8(tag));
        }
        const auto ownGroup = entry.folder.empty() ? TRANS("My presets") : fromUtf8(entry.folder);
        items.push_back({
            .key = "preset/" + entry.key(),
            .name = entry.preset.name,
            .group = (entry.isBuiltIn() ? TRANS("Built-in") : ownGroup).toStdString(),
            .hint = tags.joinIntoString(", ").toStdString(),
            .tags = entry.preset.tags,
        });
    }
}

void BrowserView::fillFilterMenus() {
    juce::StringArray groups;
    for (const auto& item : items) {
        groups.addIfNotAlreadyThere(fromUtf8(item.group));
    }
    juce::StringArray tags;
    for (const auto& tag : model::allTags(items)) {
        tags.add(fromUtf8(tag));
    }
    fill(groupMenu, shownPage == Page::units ? TRANS("All types") : TRANS("All folders"), groups);
    fill(tagMenu, TRANS("All tags"), tags);
}

void BrowserView::updateRows() {
    const model::BrowserFilter filter{
        .search = searchField.getText().toStdString(),
        .group = chosenIn(groupMenu),
        .tag = chosenIn(tagMenu),
        .accepts = [this](std::string_view key) {
            return !favouritesOnly.getToggleState() || favourites.contains(key);
        },
    };
    rows.clear();
    std::string heading;
    for (const auto position : model::matchingItems(items, filter)) {
        if (const auto& group = items[position].group; rows.empty() || group != heading) {
            heading = group;
            rows.push_back({.heading = group, .item = std::nullopt});
        }
        rows.push_back({.heading = {}, .item = position});
    }
    list.updateContent();
    list.deselectAllRows();
    if (rows.size() > 1) {
        list.selectRow(1); // The first result, so that Return uses it at once.
    }
    updateSelection();
    list.repaint();
}

const model::BrowserItem* BrowserView::itemAt(int row) const {
    if (row < 0 || row >= static_cast<int>(rows.size())) {
        return nullptr;
    }
    const auto& position = rows[static_cast<std::size_t>(row)].item;
    return position ? &items[*position] : nullptr;
}

const model::PresetEntry* BrowserView::selectedPreset() const {
    const auto* item = itemAt(list.getSelectedRow());
    if (item == nullptr || shownPage != Page::presets) {
        return nullptr;
    }
    return &presets[static_cast<std::size_t>(item - items.data())];
}

const model::AmpEntry* BrowserView::selectedAmp() const {
    const auto* item = itemAt(list.getSelectedRow());
    if (item == nullptr || shownPage != Page::units) {
        return nullptr;
    }
    const auto match = std::ranges::find(amps, item->key, &keyOf);
    return match == amps.end() ? nullptr : &*match;
}

std::vector<std::string> BrowserView::listedNames() const {
    std::vector<std::string> names;
    for (const auto& row : rows) {
        if (row.item) {
            names.push_back(items[*row.item].name);
        }
    }
    return names;
}

void BrowserView::selectName(std::string_view name) {
    for (int row = 0; row < getNumRows(); ++row) {
        if (const auto* item = itemAt(row); item != nullptr && item->name == name) {
            list.selectRow(row);
            return;
        }
    }
}

void BrowserView::selectedRowsChanged(int /*lastRow*/) {
    updateSelection();
}

void BrowserView::updateSelection() {
    const auto* item = itemAt(list.getSelectedRow());
    const auto* preset = selectedPreset();
    const auto emptyText =
        rows.empty() ? TRANS("Nothing matches. Try fewer words or filters.") : juce::String{};
    hint.setText(item != nullptr ? fromUtf8(item->hint) : emptyText, juce::dontSendNotification);
    useButton.setEnabled(item != nullptr);
    favouriteButton.setEnabled(item != nullptr);
    favouriteButton.setButtonText(
        item != nullptr && favourites.contains(item->key) ? TRANS("Unfavourite")
                                                          : TRANS("Favourite")
    );
    exportButton.setEnabled(preset != nullptr);
    const auto* amp = selectedAmp();
    renameButton.setEnabled(amp != nullptr);
    removeButton.setEnabled(amp != nullptr || (preset != nullptr && !preset->isBuiltIn()));
    removeButton.setButtonText(TRANS("Delete"));
    isRemovalConfirmed = false;
}

void BrowserView::useSelected() {
    const auto* item = itemAt(list.getSelectedRow());
    if (item == nullptr) {
        return;
    }
    if (const auto* entry = selectedPreset()) {
        rig.restore(entry->preset.units);
        if (onPresetLoaded) {
            onPresetLoaded();
        }
        return;
    }
    if (const auto* entry = selectedAmp()) {
        if (onAmpChosen) {
            onAmpChosen(unitStateOf(entry->amp));
        }
        return;
    }
    if (onUnitChosen) {
        onUnitChosen(std::string_view{item->key}.substr(std::string_view{"unit/"}.size()));
    }
}

void BrowserView::toggleFavourite() {
    const auto* item = itemAt(list.getSelectedRow());
    if (item == nullptr) {
        return;
    }
    if (!favourites.toggle(item->key)) {
        hint.setText(TRANS("The favourites couldn't be written."), juce::dontSendNotification);
        return;
    }
    if (favouritesOnly.getToggleState()) {
        updateRows();
    } else {
        updateSelection();
        list.repaint();
    }
}

void BrowserView::saveAmp(const model::UnitInfo& unit) {
    isSavingFromRig = true;
    showPage(Page::units);
    showForm(&ampPanel);
    ampPanel.openForSaving(model::savedAmpFrom(unit, {}));
}

void BrowserView::renameSelected() {
    if (const auto* entry = selectedAmp()) {
        isSavingFromRig = false;
        showForm(&ampPanel);
        ampPanel.openForRenaming(*entry);
    }
}

void BrowserView::removeSelected() {
    const auto* preset = selectedPreset();
    const auto* amp = selectedAmp();
    if (preset == nullptr && amp == nullptr) {
        return;
    }
    if (!isRemovalConfirmed) {
        isRemovalConfirmed = true;
        removeButton.setButtonText(TRANS("Really delete?"));
        return;
    }
    const bool wasRemoved = amp != nullptr ? ampLibrary.remove(*amp) : library.remove(*preset);
    showPage(shownPage);
    if (!wasRemoved) {
        hint.setText(TRANS("The file couldn't be deleted."), juce::dontSendNotification);
    }
}

void BrowserView::showForm(juce::Component* form) {
    savePanel.setVisible(form == &savePanel);
    ampPanel.setVisible(form == &ampPanel);
    const bool isPresets = shownPage == Page::presets;
    for (juce::Component* child : std::initializer_list<juce::Component*>{
             &list, &hint, &useButton, &favouriteButton, &removeButton
         }) {
        child->setVisible(form == nullptr);
    }
    for (auto* button : {&saveButton, &importButton, &exportButton}) {
        button->setVisible(isPresets && form == nullptr);
    }
    renameButton.setVisible(!isPresets && form == nullptr);
}

void BrowserView::showSavePanel(bool shouldShow) {
    showForm(shouldShow ? &savePanel : nullptr);
    if (shouldShow) {
        savePanel.open();
    }
}

void BrowserView::importPreset() {
    fileChooser = std::make_unique<juce::FileChooser>(
        TRANS("Choose a preset to import"), juce::File{}, "*.valtorpreset"
    );
    constexpr int browserFlags =
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    fileChooser->launchAsync(browserFlags, [this](const juce::FileChooser& chooser) {
        if (const auto file = chooser.getResult(); file != juce::File{}) {
            const auto result = library.import(toPath(file));
            showPage(Page::presets);
            showResult(result);
        }
    });
}

void BrowserView::exportSelected() {
    const auto* entry = selectedPreset();
    if (entry == nullptr) {
        return;
    }
    const auto fileName = fromUtf8(model::safeFileName(entry->preset.name)) +
                          fromUtf8(std::string{model::PresetLibrary::fileExtension});
    const auto folder = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    fileChooser = std::make_unique<juce::FileChooser>(
        TRANS("Export the preset"), folder.getChildFile(fileName), "*.valtorpreset"
    );
    // JUCE defines these flags as signed numbers.
    // NOLINTNEXTLINE(bugprone-signed-bitwise)
    constexpr int browserFlags = juce::FileBrowserComponent::saveMode |
                                 juce::FileBrowserComponent::canSelectFiles |
                                 juce::FileBrowserComponent::warnAboutOverwriting;
    fileChooser->launchAsync(
        browserFlags, [this, text = toJson(entry->preset)](const juce::FileChooser& chooser) {
            const auto file = chooser.getResult();
            if (file != juce::File{} && !model::writeTextFile(toPath(file), text)) {
                showResult(model::SaveResult::failed);
            }
        }
    );
}

void BrowserView::showResult(model::SaveResult result) {
    juce::String text;
    switch (result) {
    case model::SaveResult::saved:
        return;
    case model::SaveResult::alreadyExists:
        text = TRANS("You already have a preset with this name.");
        break;
    case model::SaveResult::unusableName:
        text = TRANS("The preset's name can't be used.");
        break;
    case model::SaveResult::failed:
        text = TRANS("The file couldn't be read or written.");
        break;
    }
    hint.setText(text, juce::dontSendNotification);
}

juce::Colour BrowserView::colourOf(const model::BrowserItem& item) const {
    if (shownPage == Page::units) {
        for (const auto* unit : engine::allUnitDescriptions()) {
            if (item.key == "unit/" + std::string{unit->id}) {
                return styleFor(unit->category).colour;
            }
        }
        return styleFor(engine::UnitCategory::amp).colour; // A saved one.
    }
    return colours::accent;
}

void BrowserView::paintListBoxItem(
    int row, juce::Graphics& graphics, int width, int height, bool isSelected
) {
    if (row < 0 || row >= getNumRows()) {
        return;
    }
    auto area = juce::Rectangle<int>{width, height}.reduced(gap, 0);
    const auto* item = itemAt(row);
    if (item == nullptr) {
        graphics.setColour(colours::quietText);
        graphics.setFont(juce::FontOptions{headingFontSize, juce::Font::bold});
        graphics.drawText(
            fromUtf8(rows[static_cast<std::size_t>(row)].heading),
            area,
            juce::Justification::centredLeft
        );
        return;
    }
    if (isSelected) {
        graphics.fillAll(colours::outline);
    }
    constexpr int barWidth = 4;
    constexpr int barMargin = 5;
    graphics.setColour(colourOf(*item));
    graphics.fillRect(area.removeFromLeft(barWidth).reduced(0, barMargin));
    area.removeFromLeft(gap);
    if (favourites.contains(item->key)) {
        juce::Path star;
        const auto place = area.removeFromRight(height).toFloat();
        star.addStar(place.getCentre(), 5, place.getHeight() * 0.13F, place.getHeight() * 0.3F);
        graphics.setColour(colours::accent);
        graphics.fillPath(star);
    }
    graphics.setColour(colours::text);
    graphics.setFont(itemFontSize);
    graphics.drawText(fromUtf8(item->name), area, juce::Justification::centredLeft);
}

juce::String BrowserView::getNameForRow(int row) {
    if (const auto* item = itemAt(row)) {
        return fromUtf8(item->name);
    }
    return row < getNumRows() ? fromUtf8(rows[static_cast<std::size_t>(row)].heading)
                              : juce::String{};
}

void BrowserView::listBoxItemDoubleClicked(int /*row*/, const juce::MouseEvent& /*event*/) {
    useSelected();
}

void BrowserView::returnKeyPressed(int /*row*/) {
    useSelected();
}

void BrowserView::paint(juce::Graphics& graphics) {
    graphics.setColour(colours::panel);
    graphics.fillRoundedRectangle(getLocalBounds().toFloat(), cornerSize);
}

void BrowserView::resized() {
    auto area = getLocalBounds().reduced(padding);
    auto top = area.removeFromTop(controlHeight);
    unitsButton.setBounds(top.removeFromLeft(pageButtonWidth));
    presetsButton.setBounds(top.removeFromLeft(pageButtonWidth));
    top.removeFromLeft(gap);
    favouritesOnly.setBounds(top.removeFromRight(favouritesWidth));
    top.removeFromRight(gap);
    tagMenu.setBounds(top.removeFromRight(menuWidth));
    top.removeFromRight(gap);
    groupMenu.setBounds(top.removeFromRight(menuWidth));
    top.removeFromRight(gap);
    searchField.setBounds(top);
    area.removeFromTop(gap);
    savePanel.setBounds(area);
    ampPanel.setBounds(area);

    auto buttons = area.removeFromBottom(controlHeight);
    const std::array<juce::Component*, 6> buttonRow{
        &useButton, &favouriteButton, &saveButton, &importButton, &exportButton, &removeButton
    };
    const int buttonWidth = (buttons.getWidth() + gap) / static_cast<int>(buttonRow.size()) - gap;
    for (auto* button : buttonRow) {
        button->setBounds(buttons.removeFromLeft(buttonWidth));
        buttons.removeFromLeft(gap);
    }
    renameButton.setBounds(saveButton.getBounds()); // They are never shown together.
    hint.setBounds(area.removeFromBottom(hintHeight));
    list.setBounds(area);
}

} // namespace valtor::ui
