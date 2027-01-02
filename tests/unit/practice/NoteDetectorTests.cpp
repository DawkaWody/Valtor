#include "standalone/practice/NoteDetector.h"
#include "tests/support/PracticeRig.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <random>

using valtor::standalone::NoteDetector;
using valtor::tests::SineSource;

namespace {

/// Feeds the sound in blocks and returns the sample at which a note began.
std::optional<int> findNote(NoteDetector& detector, std::vector<float> sound, int blockSize = 64) {
    for (std::size_t start = 0; start < sound.size();) {
        const auto length = std::min(static_cast<std::size_t>(blockSize), sound.size() - start);
        if (const auto note = detector.findNote(std::span{sound}.subspan(start, length))) {
            return static_cast<int>(start) + *note;
        }
        start += length;
    }
    return std::nullopt;
}

/// Lets the detector get used to a sound.
void hear(NoteDetector& detector, const std::vector<float>& sound) {
    static_cast<void>(detector.findNote(sound));
    detector.startListening();
}

/// Hum as single-coil pickups catch it, with some hiss.
std::vector<float> hum(int numSamples, float level) {
    std::vector<float> sound(static_cast<std::size_t>(numSamples));
    std::mt19937 random{1}; // NOLINT(cert-msc32-c,cert-msc51-cpp): the same every time.
    std::uniform_real_distribution<float> hiss{-0.1F, 0.1F};
    SineSource mains{50.0, 0.6F * level};
    SineSource third{150.0, 0.25F * level};
    SineSource fifth{250.0, 0.15F * level};
    const auto a = mains.take(numSamples);
    const auto b = third.take(numSamples);
    const auto c = fifth.take(numSamples);
    for (std::size_t i = 0; i < sound.size(); ++i) {
        sound[i] = a[i] + b[i] + c[i] + level * hiss(random);
    }
    return sound;
}

/// A plucked note that decays.
void addNote(std::vector<float>& sound, int start, double frequency, float level) {
    SineSource tone{frequency, level};
    const auto length = static_cast<int>(sound.size()) - start;
    const auto note = tone.take(length);
    for (std::size_t i = 0; i < note.size(); ++i) {
        const float decay = std::exp(-static_cast<float>(i) / 24000.0F);
        sound[static_cast<std::size_t>(start) + i] += decay * note[i];
    }
}

} // namespace

TEST_CASE("NoteDetector finds the beginning of a note over hum", "[practice][note]") {
    const float humLevel = GENERATE(0.0F, 0.003F, 0.02F);
    const double frequency = GENERATE(41.2, 82.4, 330.0, 1200.0);
    const int blockSize = GENERATE(16, 1024);
    NoteDetector detector;
    detector.prepare(48000.0);
    hear(detector, hum(48000, humLevel)); // Whole cycles, so it continues evenly.
    auto sound = hum(96000, humLevel);
    addNote(sound, 60000, frequency, 0.25F);

    const auto note = findNote(detector, sound, blockSize);

    REQUIRE(note);
    // Never after the attack, and not much before it.
    CHECK(*note <= 60000);
    CHECK(*note > 60000 - 48 * 28);
}

TEST_CASE("NoteDetector ignores steady hum", "[practice][note]") {
    const float level = GENERATE(0.001F, 0.007F, 0.05F);
    NoteDetector detector;
    detector.prepare(48000.0);
    hear(detector, hum(48000, level));

    CHECK_FALSE(findNote(detector, hum(480000, level)));
}

TEST_CASE("NoteDetector ignores hum that appears with the volume knob", "[practice][note]") {
    NoteDetector detector;
    detector.prepare(48000.0);
    hear(detector, std::vector<float>(48000));

    CHECK_FALSE(findNote(detector, hum(96000, 0.007F)));
}

TEST_CASE("NoteDetector ignores a crackle", "[practice][note]") {
    NoteDetector detector;
    detector.prepare(48000.0);
    std::vector<float> sound(48000);
    std::fill_n(sound.begin() + 24000, 20, 0.5F);

    CHECK_FALSE(findNote(detector, sound));
}

TEST_CASE("NoteDetector hears a new note after an old one has faded", "[practice][note]") {
    NoteDetector detector;
    detector.prepare(48000.0);
    std::vector<float> sound(200000);
    addNote(sound, 0, 110.0, 0.3F);
    hear(detector, std::vector<float>(sound.begin(), sound.begin() + 48000));
    addNote(sound, 150000, 110.0, 0.3F);

    const auto note = findNote(detector, std::vector<float>(sound.begin() + 48000, sound.end()));

    REQUIRE(note);
    CHECK(*note <= 102000);
    CHECK(*note > 102000 - 48 * 50);
}
