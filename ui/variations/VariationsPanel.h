#pragma once

#include "model/rig/RigController.h"
#include "model/variations/VariationAudition.h"
#include "ui/variations/VariationWorker.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace valtor::ui {

/// Suggests variations of the current sound, plays them and keeps one.
///
/// Keyboard: the left and right arrow keys go through the original and the
/// variations, and Escape closes the panel.
class VariationsPanel final : public juce::Component {
public:
    VariationsPanel(
        model::RigController& rigController, model::VariationAudition& variationAudition
    );
    /// Brings the original back.
    ~VariationsPanel() override;

    /// Call it when the panel has been hidden. The original plays again.
    void close();

    /// Shows what has changed. Call it regularly while the panel is visible.
    void update();

    /// The same as clicking the buttons. Listening to nothing plays the original.
    void suggest();
    void listenTo(std::optional<std::size_t> variation);
    void keep();

    /// Locks a unit, so that variations leave it alone.
    void setLocked(model::InstanceId unit, bool shouldBeLocked);

    [[nodiscard]] bool isWorking() const { return worker.isWorking(); }

    [[nodiscard]] std::size_t numVariations() const { return suggestions.variations.size(); }

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

    /// Provides the level before the rig, in dB.
    std::function<float()> inputLevelDb;
    /// Called when a variation has become part of the rig.
    std::function<void()> onKept;
    std::function<void()> onCloseRequested;

private:
    static constexpr std::size_t numSuggestions = 4;

    void setUpLimits();
    void setUpListening();
    void showLocks();
    void placeLocks();
    void showResult(model::VariationSet result);
    void forgetSuggestions(const juce::String& message);
    void updateButtons();

    model::RigController& rig;
    model::VariationAudition& audition;
    VariationWorker worker;
    model::VariationSet suggestions;
    std::optional<std::size_t> playing;
    std::uint64_t nextSeed;
    int shownRevision = -1;
    std::set<model::InstanceId> lockedUnits;

    juce::Label reachLabel;
    juce::Slider reach{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::ToggleButton switchButton;
    juce::TextButton suggestButton;
    juce::TextButton originalButton;
    std::array<juce::TextButton, numSuggestions> variationButtons;
    juce::TextButton keepButton;
    juce::Label description;
    juce::Label lockLabel;
    juce::Viewport lockView;
    juce::Component lockArea;
    std::vector<std::unique_ptr<juce::ToggleButton>> lockButtons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VariationsPanel)
};

} // namespace valtor::ui
