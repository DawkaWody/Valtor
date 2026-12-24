#pragma once

#include "model/library/BrowserItem.h"
#include "model/library/Favourites.h"
#include "model/library/PresetLibrary.h"
#include "model/rig/RigController.h"
#include "ui/browser/SavePresetPanel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::ui {

/// Finds units and presets by name, kind, tag or favourite.
class BrowserView final : public juce::Component, private juce::ListBoxModel {
public:
    enum class Page { units, presets };

    /// The folder holds the user's presets and favourites. It may not exist yet.
    BrowserView(model::RigController& rigController, const std::filesystem::path& libraryFolder);
    ~BrowserView() override;

    /// Shows a page and reads the library again.
    void showPage(Page newPage);

    [[nodiscard]] Page page() const { return shownPage; }

    void search(const juce::String& text);

    /// The names in the list, from top to bottom.
    [[nodiscard]] std::vector<std::string> listedNames() const;

    /// Selects the first item with this name, if it is listed.
    void selectName(std::string_view name);

    /// Adds the selected unit or loads the selected preset.
    void useSelected();

    void toggleFavourite();

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// Asks the owner to put a unit into the rig.
    std::function<void(std::string_view unitId)> onUnitChosen;
    /// Called after a preset replaced the rig.
    std::function<void()> onPresetLoaded;

private:
    /// A line in the list: a heading, or an item if it has a position.
    struct Row {
        std::string heading;
        std::optional<std::size_t> item;
    };

    int getNumRows() override { return static_cast<int>(rows.size()); }

    void paintListBoxItem(
        int row, juce::Graphics& graphics, int width, int height, bool isSelected
    ) override;
    juce::String getNameForRow(int row) override;
    void selectedRowsChanged(int lastRow) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent& event) override;
    void returnKeyPressed(int row) override;

    void setUpControls();
    void readUnits();
    void readPresets();
    void fillFilterMenus();
    void updateRows();
    void updateSelection();
    void showSavePanel(bool shouldShow);
    void removeSelected();
    void importPreset();
    void exportSelected();
    void showResult(model::SaveResult result);
    [[nodiscard]] const model::BrowserItem* itemAt(int row) const;
    [[nodiscard]] const model::PresetEntry* selectedPreset() const;
    [[nodiscard]] juce::Colour colourOf(const model::BrowserItem& item) const;

    model::RigController& rig;
    model::PresetLibrary library;
    model::Favourites favourites;
    Page shownPage = Page::units;
    std::vector<model::BrowserItem> items;
    std::vector<model::PresetEntry> presets;
    std::vector<Row> rows;
    bool isRemovalConfirmed = false;

    juce::TextButton unitsButton;
    juce::TextButton presetsButton;
    juce::TextEditor searchField;
    juce::ComboBox groupMenu;
    juce::ComboBox tagMenu;
    juce::ToggleButton favouritesOnly;
    juce::ListBox list;
    juce::Label hint;
    juce::TextButton useButton;
    juce::TextButton favouriteButton;
    juce::TextButton saveButton;
    juce::TextButton removeButton;
    juce::TextButton importButton;
    juce::TextButton exportButton;
    SavePresetPanel savePanel;
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BrowserView)
};

} // namespace valtor::ui
