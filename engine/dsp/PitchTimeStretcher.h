#pragma once

#include <array>
#include <memory>

namespace valtor::engine {

/// Changes the speed and the pitch of stereo sound independently of each other, with
/// the library Signalsmith Stretch.
///
/// The caller chooses the speed by the number of input samples it hands over for each
/// output sample. The sound comes out late, see inputLatency() and outputLatency().
/// Its work is spread evenly over the output, so that small blocks don't cause peaks.
class PitchTimeStretcher {
public:
    /// The left and right channel.
    using Input = std::array<const float*, 2>;
    using Output = std::array<float*, 2>;

    PitchTimeStretcher();
    ~PitchTimeStretcher();
    PitchTimeStretcher(const PitchTimeStretcher&) = delete;
    PitchTimeStretcher& operator=(const PitchTimeStretcher&) = delete;
    PitchTimeStretcher(PitchTimeStretcher&&) = delete;
    PitchTimeStretcher& operator=(PitchTimeStretcher&&) = delete;

    /// Allocates. Nothing else does.
    void prepare(int sampleRate);

    /// How far the input must be ahead of the moment that is worked on.
    [[nodiscard]] int inputLatency() const noexcept;

    /// How far the output is behind the moment that is worked on.
    [[nodiscard]] int outputLatency() const noexcept;

    /// The number of input samples that start() needs.
    [[nodiscard]] int startLength() const noexcept;

    /// Forgets everything. Call this before start(), but not in the same audio block,
    /// because each of them takes a while.
    void reset() noexcept;

    /// Continues after these samples, which come out only in part. The speed is that of
    /// the next output.
    void start(Input input, double speed) noexcept;

    /// In semitones. Changes without a click, with the next piece of work.
    void setPitch(float semitones) noexcept;

    /// Neither count may be larger than startLength().
    void process(Input input, int numInputs, Output output, int numOutputs) noexcept;

private:
    /// Keeps the library out of this header.
    struct Library;

    std::unique_ptr<Library> library;
};

} // namespace valtor::engine
