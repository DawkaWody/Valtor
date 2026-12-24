#include "ui/units/SpeakerView.h"

#include "ui/theme/Colours.h"

#include <optional>

namespace valtor::ui {

namespace {

constexpr int markerSize = 24;
constexpr int speakerWidth = 34;
constexpr int captionWidth = 60;
constexpr int captionHeight = 14;
constexpr float captionFontSize = 12.0F;
constexpr float cornerSize = 6.0F;
constexpr float lineWidth = 2.0F;
constexpr float offOpacity = 0.4F;
constexpr float selectedOffOpacity = 0.7F;

constexpr float keyStep = 0.02F;
constexpr float largeKeyStep = 0.1F;

/// The direction of an arrow key, with up as towards the edge of the cone.
std::optional<SpeakerView::Place> directionOf(const juce::KeyPress& key) {
    if (key.isKeyCode(juce::KeyPress::upKey)) {
        return SpeakerView::Place{.position = 1.0F};
    }
    if (key.isKeyCode(juce::KeyPress::downKey)) {
        return SpeakerView::Place{.position = -1.0F};
    }
    if (key.isKeyCode(juce::KeyPress::rightKey)) {
        return SpeakerView::Place{.distance = 1.0F};
    }
    if (key.isKeyCode(juce::KeyPress::leftKey)) {
        return SpeakerView::Place{.distance = -1.0F};
    }
    return std::nullopt;
}

} // namespace

/// One microphone in the picture.
class SpeakerView::Marker final : public juce::Component {
public:
    Marker(SpeakerView& ownerView, int markerIndex)
        : owner(ownerView)
        , index(markerIndex) {
        const auto name = TRANS("Microphone") + " " + juce::String{index + 1};
        setTitle(name);
        setHelpText(TRANS("Drag it, or use the arrow keys. Hold Shift for larger steps."));
        setWantsKeyboardFocus(true);
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        setSize(markerSize, markerSize);
    }

    void paint(juce::Graphics& graphics) override {
        const auto circle = getLocalBounds().toFloat().reduced(lineWidth);
        const float opacity = isOn ? 1.0F : offOpacity;
        graphics.setColour(
            isSelected ? owner.colour.withAlpha(isOn ? 1.0F : selectedOffOpacity) : colours::panel
        );
        graphics.fillEllipse(circle);
        graphics.setColour(
            hasKeyboardFocus(false) ? colours::text : owner.colour.withAlpha(opacity)
        );
        graphics.drawEllipse(circle, lineWidth);
        graphics.setColour(isSelected ? colours::background : colours::text.withAlpha(opacity));
        graphics.drawText(juce::String{index + 1}, getLocalBounds(), juce::Justification::centred);
    }

    bool hitTest(int x, int y) override {
        const auto centre = getLocalBounds().getCentre();
        return centre.getDistanceFrom({x, y}) <= markerSize / 2;
    }

    void mouseDown(const juce::MouseEvent& event) override {
        grabbedAt = event.getPosition() - getLocalBounds().getCentre();
        isDragged = true;
        owner.onSelected(index);
        owner.onMoveStarted(index);
    }

    void mouseDrag(const juce::MouseEvent& event) override {
        const auto centre = event.getEventRelativeTo(&owner).getPosition() - grabbedAt;
        owner.move(index, owner.placeAt(centre));
    }

    void mouseUp(const juce::MouseEvent& /*event*/) override {
        isDragged = false;
        owner.onMoveFinished(index);
    }

    bool keyPressed(const juce::KeyPress& key) override {
        const auto direction = directionOf(key);
        if (!direction) {
            return false;
        }
        const float step = key.getModifiers().isShiftDown() ? largeKeyStep : keyStep;
        owner.onMoveStarted(index);
        owner.move(
            index,
            {.position = current.position + step * direction->position,
             .distance = current.distance + step * direction->distance}
        );
        owner.onMoveFinished(index);
        return true;
    }

    void focusGained(FocusChangeType /*cause*/) override {
        owner.onSelected(index);
        repaint();
    }

    void focusLost(FocusChangeType /*cause*/) override { repaint(); }

    Place current;
    bool isOn = true;
    bool isSelected = false;
    bool isDragged = false;

private:
    SpeakerView& owner;
    int index;
    juce::Point<int> grabbedAt;
};

SpeakerView::SpeakerView(juce::Colour colourToUse)
    : colour(colourToUse) {
    for (int i = 0; i < numMicrophones; ++i) {
        auto& marker = markers.at(static_cast<std::size_t>(i));
        marker = std::make_unique<Marker>(*this, i);
        addAndMakeVisible(*marker);
    }
}

SpeakerView::~SpeakerView() = default;

void SpeakerView::setMicrophone(int index, Place newPlace, bool isOn) {
    auto& marker = *markers.at(static_cast<std::size_t>(index));
    if (marker.isDragged) {
        return;
    }
    if (marker.isOn != isOn) {
        marker.isOn = isOn;
        marker.repaint();
    }
    marker.current = newPlace;
    place(marker);
}

void SpeakerView::select(int index) {
    for (int i = 0; i < numMicrophones; ++i) {
        auto& marker = *markers.at(static_cast<std::size_t>(i));
        marker.isSelected = i == index;
        if (marker.isSelected) {
            marker.toFront(false);
        }
        marker.repaint();
    }
}

/// Where the centres of the microphones can be.
juce::Rectangle<int> SpeakerView::placeArea() const {
    return getLocalBounds().withTrimmedLeft(speakerWidth).reduced(markerSize / 2 + 2);
}

void SpeakerView::place(Marker& marker) const {
    const auto area = placeArea().toFloat();
    const juce::Point<float> centre{
        area.getX() + marker.current.distance * area.getWidth(),
        area.getBottom() - marker.current.position * area.getHeight(),
    };
    marker.setCentrePosition(centre.roundToInt());
}

SpeakerView::Place SpeakerView::placeAt(juce::Point<int> centre) const {
    const auto area = placeArea().toFloat();
    const auto point = centre.toFloat();
    return {
        .position = (area.getBottom() - point.y) / juce::jmax(1.0F, area.getHeight()),
        .distance = (point.x - area.getX()) / juce::jmax(1.0F, area.getWidth()),
    };
}

void SpeakerView::move(int index, Place newPlace) {
    auto& marker = *markers.at(static_cast<std::size_t>(index));
    marker.current = {
        .position = juce::jlimit(0.0F, 1.0F, newPlace.position),
        .distance = juce::jlimit(0.0F, 1.0F, newPlace.distance),
    };
    place(marker);
    onMoved(index, marker.current);
}

void SpeakerView::paint(juce::Graphics& graphics) {
    const auto bounds = getLocalBounds().toFloat();
    graphics.setColour(colours::background);
    graphics.fillRoundedRectangle(bounds, cornerSize);

    // The cone from its centre, at the bottom, to its edge. A microphone's
    // centre can be at the same heights.
    const auto area = placeArea().toFloat();
    const auto front = static_cast<float>(speakerWidth);
    const float depth = front * 0.7F;
    const float capTop = area.getBottom() - area.getHeight() * 0.35F;
    juce::Path cone;
    cone.startNewSubPath(front, area.getY());
    cone.lineTo(front - depth * 0.7F, capTop);
    cone.quadraticTo(front - depth * 0.1F, capTop, front - depth * 0.1F, area.getBottom());
    graphics.setColour(colour);
    graphics.strokePath(cone, juce::PathStrokeType{lineWidth});
    graphics.setColour(colours::outline);
    graphics.drawVerticalLine(speakerWidth, bounds.getY(), area.getY());
    graphics.drawHorizontalLine(
        juce::roundToInt(area.getBottom()), front, bounds.getRight() - cornerSize
    );

    graphics.setColour(colours::quietText);
    graphics.setFont(juce::FontOptions{captionFontSize});
    auto captions = getLocalBounds().withTrimmedLeft(speakerWidth + 4).reduced(2);
    auto topRow = captions.removeFromTop(captionHeight);
    auto bottomRow = captions.removeFromBottom(captionHeight);
    graphics.drawText(
        TRANS("Edge"), topRow.removeFromLeft(captionWidth), juce::Justification::left
    );
    graphics.drawText(
        TRANS("Centre"), bottomRow.removeFromLeft(captionWidth), juce::Justification::left
    );
    graphics.drawText(
        TRANS("Farther"), bottomRow.removeFromRight(captionWidth), juce::Justification::right
    );
}

void SpeakerView::resized() {
    for (const auto& marker : markers) {
        place(*marker);
    }
}

} // namespace valtor::ui
