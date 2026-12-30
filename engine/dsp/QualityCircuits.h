#pragma once

#include "engine/core/AudioBlock.h"
#include "engine/core/Unit.h"
#include "engine/dsp/QualityFade.h"

#include <array>
#include <cstddef>
#include <vector>

namespace valtor::engine {

/// The circuit of a distorting unit, once for every channel and quality. All are
/// ready, so that the quality can change while playing.
///
/// A circuit is created from a Quality and has prepare(sampleRate), reset() and
/// process(input), which takes and returns one sample at the normal rate.
template <typename Circuit>
class QualityCircuits {
public:
    void prepare(const ProcessSpec& spec) {
        channels.assign(
            static_cast<std::size_t>(spec.numChannels),
            {Circuit{Quality::eco}, Circuit{Quality::normal}, Circuit{Quality::high}}
        );
        forAll([&spec](Circuit& circuit) { circuit.prepare(spec.sampleRate); });
        fade.prepare(spec.sampleRate);
    }

    void reset() noexcept {
        forAll([](Circuit& circuit) { circuit.reset(); });
        fade.reset();
    }

    /// Asks for a quality before every block. The callback receives each circuit
    /// that starts to play, to give it the current knob positions before its reset.
    template <typename Callback>
    void setQuality(Quality quality, Callback setKnobs) noexcept {
        if (fade.start(quality)) {
            for (auto& channel : channels) {
                Circuit& circuit = channel[static_cast<std::size_t>(quality)];
                setKnobs(circuit);
                circuit.reset();
            }
        }
    }

    template <typename Callback>
    void forAll(Callback callback) noexcept {
        for (auto& channel : channels) {
            for (Circuit& circuit : channel) {
                callback(circuit);
            }
        }
    }

    /// Visits only the circuits that are running.
    template <typename Callback>
    void forRunning(Callback callback) noexcept {
        const auto playing = static_cast<std::size_t>(fade.playing());
        const auto coming = static_cast<std::size_t>(fade.coming());
        for (auto& channel : channels) {
            callback(channel[playing]);
            if (coming != playing) {
                callback(channel[coming]);
            }
        }
    }

    /// Plays a block. The callback runs before each sample, may move the knobs of
    /// the running circuits, and returns the gain of the output.
    template <typename Callback>
    void process(AudioBlock block, Callback nextGain) noexcept {
        for (std::size_t i = 0; i < static_cast<std::size_t>(block.numSamples()); ++i) {
            const double gain = nextGain();
            const auto playing = static_cast<std::size_t>(fade.playing());
            const auto coming = static_cast<std::size_t>(fade.coming());
            const double comingShare = fade.advance();
            for (int index = 0; index < block.numChannels(); ++index) {
                auto& channel = channels[static_cast<std::size_t>(index)];
                float& audio = block.channel(index)[i];
                const double input = audio;
                double output = channel[playing].process(input);
                if (coming != playing) {
                    output += comingShare * (channel[coming].process(input) - output);
                }
                audio = static_cast<float>(gain * output);
            }
        }
    }

private:
    std::vector<std::array<Circuit, numQualities>> channels;
    QualityFade fade;
};

} // namespace valtor::engine
