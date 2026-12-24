#pragma once

#include "engine/core/UnitFile.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <exception>

namespace valtor::engine {

/// Thrown and caught inside the capture reader only.
struct CaptureRefusal final : std::exception {
    explicit CaptureRefusal(FileProblem reason) noexcept
        : problem(reason) {}

    FileProblem problem;
};

/// A network's layout, written anew from checked values.
struct NetworkShape {
    nlohmann::json config;
    /// The library reads past the end if a file has fewer.
    std::size_t numWeights;
};

/// The value of a key, or a refusal if it is missing.
[[nodiscard]] const nlohmann::json& member(const nlohmann::json& object, const char* key);

/// Both throw a CaptureRefusal unless the network can be played safely.
[[nodiscard]] NetworkShape checkedWaveNetShape(const nlohmann::json& config);
[[nodiscard]] NetworkShape checkedLstmShape(const nlohmann::json& config);

} // namespace valtor::engine
