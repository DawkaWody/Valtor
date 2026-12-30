#pragma once

#include "standalone/audio/AudioToolChain.h"
#include "standalone/practice/Looper.h"
#include "standalone/practice/Metronome.h"
#include "standalone/recorder/TakeDesk.h"
#include "tests/support/FakeAudioDevice.h"
#include "tests/support/SoundFiles.h"
#include "tests/support/TemporaryFolder.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <memory>
#include <vector>

namespace valtor::tests {

/// Everything around a TakeDesk as in the app, with all tools in their real order, a device that
/// plays on request and all files in a temporary folder.
class RecordingStudio {
public:
    static constexpr int blockSize = 64;

    RecordingStudio() {
        processor.rigController().restore({});
        openDesk();
    }

    ~RecordingStudio() { closeDesk(); }

    RecordingStudio(const RecordingStudio&) = delete;
    RecordingStudio& operator=(const RecordingStudio&) = delete;
    RecordingStudio(RecordingStudio&&) = delete;
    RecordingStudio& operator=(RecordingStudio&&) = delete;

    /// Starts the part of the app that records. Used again, it is the next start.
    void openDesk() {
        shelf = std::make_unique<standalone::SessionShelf>(
            settings, sessionsFolder(), metronome, [this](const juce::File& file) {
                const auto trash = toFile(folder.path() / "trash");
                return hasTrash && trash.createDirectory().wasOk() &&
                       file.moveFileTo(trash.getNonexistentChildFile("take", ""));
            }
        );
        desk = std::make_unique<standalone::TakeDesk>(
            processor,
            *shelf,
            metronome,
            standalone::TakeRecorder::Options{
                .patienceMs = 3600000, .freeSpace = [this](const juce::File&) { return freeBytes; }
            }
        );
        player.setProcessor(&processor);
        chain = std::make_unique<standalone::AudioToolChain>(
            player,
            std::vector<standalone::AudioTool*>{
                &desk->recorder(), &desk->player(), &looper, &metronome
            }
        );
        chain->audioDeviceAboutToStart(&device);
    }

    /// As when the app is closed: the device first.
    void closeDesk() {
        chain.reset();
        player.setProcessor(nullptr);
        desk.reset();
        shelf.reset();
    }

    void playBlock() {
        const std::vector<float> guitar(blockSize, guitarLevel);
        left.assign(blockSize, 0.0F);
        right.assign(blockSize, 0.0F);
        const std::array<const float*, 1> inputs{guitar.data()};
        const std::array<float*, 2> outputs{left.data(), right.data()};
        chain->audioDeviceIOCallbackWithContext(inputs.data(), 1, outputs.data(), 2, blockSize, {});
    }

    void playUntil(const std::function<bool()>& isDone) {
        REQUIRE(waitUntil([&] {
            playBlock();
            desk->update();
            return isDone();
        }));
    }

    /// Records a short take and returns once it is saved.
    void recordTake(double seconds = 0.1) {
        playBlock();
        desk->toggleRecording();
        REQUIRE(desk->isRecording());
        playUntil([&] { return desk->recorder().seconds() >= seconds; });
        desk->toggleRecording();
        playUntil([&] { return !desk->isRecording(); });
    }

    [[nodiscard]] juce::File sessionsFolder() const { return toFile(folder.path() / "sessions"); }

    TemporaryFolder folder;
    juce::PropertiesFile settings{
        toFile(folder.path() / "test.settings"), juce::PropertiesFile::Options{}
    };
    bool hasTrash = true;
    juce::int64 freeBytes = juce::int64{100} * 1024 * 1024 * 1024;
    float guitarLevel = 0.25F;
    std::vector<float> left;
    std::vector<float> right;
    plugin::ValtorProcessor processor;
    FakeAudioDevice device{48000.0, blockSize};
    juce::AudioProcessorPlayer player;
    standalone::Metronome metronome;
    standalone::Looper looper{metronome};
    std::unique_ptr<standalone::SessionShelf> shelf;
    std::unique_ptr<standalone::TakeDesk> desk;
    std::unique_ptr<standalone::AudioToolChain> chain;
};

} // namespace valtor::tests
