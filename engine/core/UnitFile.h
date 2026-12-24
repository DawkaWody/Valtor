#pragma once

namespace valtor::engine {

/// Files a unit can load.
enum class FileKind {
    none,
    impulseResponse,
    neuralCapture,
};

/// Why a unit refused a file.
enum class FileProblem {
    none,
    unspecified,
    unreadable,
    tooLarge,
    damaged,
    madeByNewerVersion,
    /// A sound type or option that can't be played safely in real time.
    unsupportedType,
    unsupportedSampleRate,
    /// Too much work for a processor to play in real time.
    tooDemanding,
};

/// The equipment a capture was made of, according to its author.
enum class CapturedGear {
    unknown,
    amp,
    ampWithCabinet,
    pedal,
};

} // namespace valtor::engine
