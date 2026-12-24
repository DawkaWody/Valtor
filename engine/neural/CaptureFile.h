#pragma once

#include "engine/core/UnitFile.h"

#include <filesystem>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace valtor::engine {

/// The kinds of network that play without allocating memory or waiting.
enum class NetworkType {
    waveNet,
    lstm,
};

/// A checked capture, ready to be built.
struct Capture {
    NetworkType type = NetworkType::waveNet;
    /// The network's shape in the format of NeuralAmpModelerCore. Written anew
    /// from checked values, so nothing unexpected in a file reaches the library.
    std::string shape;
    std::vector<float> weights;
    int sampleRate = 48000;
    /// How loud it plays the training program's standard guitar signal.
    std::optional<float> loudnessDb;
    CapturedGear gear = CapturedGear::unknown;
};

/// Reads a Neural Amp Modeler file (.nam), or says why it can't be used.
/// Of a capture that contains several sizes, the largest is used.
[[nodiscard]] std::variant<Capture, FileProblem> readCapture(const std::filesystem::path& file);

} // namespace valtor::engine
