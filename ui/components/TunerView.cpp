#include "ui/components/TunerView.h"

#include "engine/analysis/PitchDetector.h"
#include "ui/theme/Colours.h"

#include <cmath>

namespace valtor::ui {

namespace {

constexpr int updatesPerSecond = 20;
/// Long enough for the lowest bass notes.
constexpr double listeningSeconds = 0.18;
/// The last note stays visible for a moment after the string has faded.
constexpr int updatesToKeepNote = updatesPerSecond;
/// How far the needle moves towards each new reading.
constexpr float smoothing = 0.35F;

constexpr float inTuneCents = 3.0F;
constexpr float scaleRangeCents = 50.0F;
constexpr float noteFontSize = 38.0F;
constexpr float detailFontSize = 14.0F;
constexpr float scaleHeight = 28.0F;
constexpr float needleWidth = 4.0F;

juce::String nameOf(const engine::MusicalNote& note) {
    return juce::String::fromUTF8(note.name.data(), static_cast<int>(note.name.size())) +
           juce::String{note.octave};
}

juce::String describe(const engine::MusicalNote& note) {
    if (std::abs(note.cents) < inTuneCents) {
        return TRANS("In tune");
    }
    const auto cents = juce::String{juce::roundToInt(std::abs(note.cents))};
    return cents + " " + (note.cents < 0.0F ? TRANS("cents flat") : TRANS("cents sharp"));
}

} // namespace

TunerView::TunerView(TunerSource tunerSource)
    : source(std::move(tunerSource)) {
    recent.reserve(engine::SampleTap::maximumCopyLength);
    setTitle(TRANS("Tuner"));
    startTimerHz(updatesPerSecond);
}

void TunerView::update() {
    if (const auto heard = listen()) {
        show(*heard);
        updatesSinceHeard = 0;
        repaint();
    } else if (note && ++updatesSinceHeard > updatesToKeepNote) {
        note.reset();
        repaint();
    }
}

std::optional<engine::MusicalNote> TunerView::listen() {
    const double sampleRate = source.sampleRate();
    if (sampleRate <= 0.0) {
        return std::nullopt;
    }
    const auto wanted = static_cast<std::size_t>(listeningSeconds * sampleRate);
    recent.resize(std::min(wanted, engine::SampleTap::maximumCopyLength));
    if (!source.samples.copyLatest(recent)) {
        return std::nullopt;
    }
    if (const auto pitch = engine::detectPitch(recent, sampleRate)) {
        return engine::noteForFrequency(pitch->frequency);
    }
    return std::nullopt;
}

void TunerView::show(const engine::MusicalNote& heard) {
    const bool isSameNote = note && note->name == heard.name && note->octave == heard.octave;
    const float previousCents = isSameNote ? note->cents : heard.cents;
    note = heard;
    note->cents = previousCents + smoothing * (heard.cents - previousCents);
}

void TunerView::paint(juce::Graphics& graphics) {
    auto area = getLocalBounds().toFloat();
    paintScale(graphics, area.removeFromBottom(scaleHeight));
    const auto detailArea = area.removeFromBottom(detailFontSize * 1.5F);

    const bool isInTune = note && std::abs(note->cents) < inTuneCents;
    graphics.setColour(
        !note ? colours::quietText : (isInTune ? colours::meterNormal : colours::text)
    );
    graphics.setFont(juce::FontOptions{noteFontSize, juce::Font::bold});
    graphics.drawText(note ? nameOf(*note) : "-", area, juce::Justification::centred);

    graphics.setColour(colours::quietText);
    graphics.setFont(detailFontSize);
    graphics.drawText(
        note ? describe(*note) : TRANS("Tuner: play one string"),
        detailArea,
        juce::Justification::centred
    );
}

void TunerView::paintScale(juce::Graphics& graphics, juce::Rectangle<float> area) const {
    constexpr int numMarksPerSide = 5;
    area.reduce(needleWidth, 0.0F);
    const auto xFor = [&area](float cents) {
        return juce::jmap(cents, -scaleRangeCents, scaleRangeCents, area.getX(), area.getRight());
    };

    graphics.setColour(colours::outline);
    for (int i = -numMarksPerSide; i <= numMarksPerSide; ++i) {
        const float x = xFor(static_cast<float>(i) * scaleRangeCents / numMarksPerSide);
        const float height = i == 0 ? area.getHeight() : area.getHeight() * 0.4F;
        graphics.fillRect(juce::Rectangle<float>{2.0F, height}.withCentre({x, area.getCentreY()}));
    }
    if (note) {
        const bool isInTune = std::abs(note->cents) < inTuneCents;
        graphics.setColour(isInTune ? colours::meterNormal : colours::accent);
        graphics.fillRoundedRectangle(
            juce::Rectangle<float>{needleWidth, area.getHeight()}.withCentre(
                {xFor(note->cents), area.getCentreY()}
            ),
            needleWidth / 2.0F
        );
    }
}

} // namespace valtor::ui
