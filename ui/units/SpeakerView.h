#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>

namespace valtor::ui {

/// A speaker seen from the side with two microphones in front of it. They can
/// be dragged, or moved with the arrow keys.
///
/// The picture shows one half of the speaker, because both halves sound alike.
class SpeakerView final : public juce::Component {
public:
    static constexpr int numMicrophones = 2;

    /// Where a microphone is. Both values go from 0 to 1.
    struct Place {
        /// From the centre of the cone to its edge.
        float position = 0.0F;
        /// From closest to farthest.
        float distance = 0.0F;
    };

    explicit SpeakerView(juce::Colour colourToUse);
    ~SpeakerView() override;

    /// Follows changes made elsewhere. Does nothing during a drag.
    void setMicrophone(int index, Place place, bool isOn);

    /// Highlights a microphone and puts it on top.
    void select(int index);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    // These come in this order. A click without a move has no changes between.
    std::function<void(int)> onMoveStarted;
    std::function<void(int, Place)> onMoved;
    std::function<void(int)> onMoveFinished;

    /// The user has clicked a microphone or reached it with the keyboard.
    std::function<void(int)> onSelected;

private:
    class Marker;

    [[nodiscard]] juce::Rectangle<int> placeArea() const;
    void place(Marker& marker) const;
    [[nodiscard]] Place placeAt(juce::Point<int> centre) const;
    void move(int index, Place place);

    juce::Colour colour;
    std::array<std::unique_ptr<Marker>, numMicrophones> markers;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpeakerView)
};

} // namespace valtor::ui
