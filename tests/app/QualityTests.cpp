#include "plugin/ValtorProcessor.h"
#include "tests/support/TemporaryFolder.h"
#include "ui/components/QualityControl.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using valtor::engine::Quality;
using valtor::model::QualitySetting;
using valtor::plugin::ValtorProcessor;
using valtor::tests::TemporaryFolder;
using valtor::ui::QualityControl;

namespace {

constexpr int blockSize = 64;
constexpr double sampleRate = 48000.0;

juce::ComboBox* choiceCalled(const juce::Component& parent, const juce::String& title) {
    for (auto* child : parent.getChildren()) {
        auto* choice = dynamic_cast<juce::ComboBox*>(child);
        if (choice != nullptr && choice->isVisible() && choice->getTitle() == title) {
            return choice;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("QualityControl is chosen with the keyboard", "[app][quality]") {
    const TemporaryFolder folder;
    const auto file = folder.path() / "quality.json";
    QualitySetting setting{file};
    const QualityControl control{setting, true};
    auto* const playing = choiceCalled(control, "Quality");
    auto* const exporting = choiceCalled(control, "Export quality");
    REQUIRE(playing != nullptr);
    REQUIRE(exporting != nullptr);
    CHECK(playing->getText() == "Normal");
    CHECK(exporting->getText() == "Same as playing");

    playing->keyPressed(juce::KeyPress{juce::KeyPress::upKey});
    playing->onChange(); // JUCE does this from its message loop, which tests don't run.
    exporting->setSelectedItemIndex(3, juce::sendNotificationSync);

    CHECK(playing->getText() == "Eco");
    CHECK(QualitySetting{file}.forPlaying() == Quality::eco);
    CHECK(QualitySetting{file}.forExport() == Quality::high);
}

TEST_CASE("QualityControl offers no export quality outside a DAW", "[app][quality]") {
    const TemporaryFolder folder;
    QualitySetting setting{folder.path() / "quality.json"};

    const QualityControl control{setting, false};

    CHECK(choiceCalled(control, "Quality") != nullptr);
    CHECK(choiceCalled(control, "Export quality") == nullptr);
}

#if JUCE_LINUX // Elsewhere, the tests can't have a settings folder of their own.

namespace {

/// Goes back to normal at the end, because all processors share the setting.
struct SharedSetting {
    explicit SharedSetting(ValtorProcessor& processor)
        : setting(processor.qualitySetting()) {}

    ~SharedSetting() {
        static_cast<void>(setting.chooseForPlaying(Quality::normal));
        static_cast<void>(setting.chooseForExport(std::nullopt));
    }

    SharedSetting(const SharedSetting&) = delete;
    SharedSetting& operator=(const SharedSetting&) = delete;
    SharedSetting(SharedSetting&&) = delete;
    SharedSetting& operator=(SharedSetting&&) = delete;

    QualitySetting& setting;
};

/// A loud note through an overdrive.
std::vector<float> playNote(ValtorProcessor& processor) {
    constexpr int numBlocks = 40;
    juce::MidiBuffer midi;
    std::vector<float> output;
    for (int block = 0; block < numBlocks; ++block) {
        juce::AudioBuffer<float> buffer{2, blockSize};
        for (int i = 0; i < blockSize; ++i) {
            const double cycles = 3000.0 * (block * blockSize + i) / sampleRate;
            buffer.setSample(
                0, i, 0.3F * static_cast<float>(std::sin(2.0 * std::numbers::pi * cycles))
            );
        }
        processor.processBlock(buffer, midi);
        output.insert(output.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + blockSize);
    }
    return output;
}

void prepareOverdrive(ValtorProcessor& processor) {
    processor.rigController().restore({{
        .unitId = "drive.midPushOverdrive",
        .parameters = {{"drive", 10.0F}},
        .file = {},
    }});
    processor.prepareToPlay(sampleRate, blockSize);
}

} // namespace

TEST_CASE("A quality chosen in one plugin reaches all others", "[app][quality]") {
    ValtorProcessor first;
    ValtorProcessor second;
    const SharedSetting shared{first};
    prepareOverdrive(second);
    const auto normal = playNote(second);

    CHECK(first.qualitySetting().chooseForPlaying(Quality::eco));
    second.prepareToPlay(sampleRate, blockSize);

    CHECK(second.qualitySetting().forPlaying() == Quality::eco);
    CHECK(playNote(second) != normal);
}

TEST_CASE("An export uses its own quality from the first sample", "[app][quality]") {
    ValtorProcessor processor;
    const SharedSetting shared{processor};
    prepareOverdrive(processor);
    CHECK(shared.setting.chooseForPlaying(Quality::high));
    const auto high = playNote(processor);
    CHECK(shared.setting.chooseForPlaying(Quality::normal));
    CHECK(shared.setting.chooseForExport(Quality::high));
    const int latency = processor.getLatencySamples();

    processor.prepareToPlay(sampleRate, blockSize);
    CHECK(playNote(processor) != high);
    processor.setNonRealtime(true);
    processor.prepareToPlay(sampleRate, blockSize);

    CHECK(playNote(processor) == high);
    CHECK(processor.getLatencySamples() == latency);
}

TEST_CASE("A DAW project neither stores nor changes the quality", "[app][quality]") {
    ValtorProcessor processor;
    const SharedSetting shared{processor};
    juce::MemoryBlock inNormal;
    processor.getStateInformation(inNormal);

    CHECK(shared.setting.chooseForPlaying(Quality::eco));
    juce::MemoryBlock inEco;
    processor.getStateInformation(inEco);
    processor.setStateInformation(inNormal.getData(), static_cast<int>(inNormal.getSize()));

    CHECK(inEco == inNormal);
    CHECK(shared.setting.forPlaying() == Quality::eco);
}

TEST_CASE("Changing the quality is no step in the undo history", "[app][quality]") {
    ValtorProcessor processor;
    const SharedSetting shared{processor};
    const int revision = processor.rigController().structureRevision();

    CHECK(shared.setting.chooseForPlaying(Quality::high));

    CHECK_FALSE(processor.rigHistory().canUndo());
    CHECK(processor.rigController().structureRevision() == revision);
}

#endif
