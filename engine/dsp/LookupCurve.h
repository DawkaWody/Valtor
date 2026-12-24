#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace valtor::engine {

/// A function calculated in advance at evenly spaced points, with straight lines
/// between them. Inputs outside the range get the value at its end.
class LookupCurve {
public:
    /// Allocates and calls the function often, so never do this on the audio thread.
    template <typename Function>
    LookupCurve(
        double minimumInput, double maximumInput, std::size_t numPoints, Function&& function
    )
        : minimum(minimumInput)
        , pointsPerUnit(static_cast<double>(numPoints - 1) / (maximumInput - minimumInput))
        , lastPosition(static_cast<double>(numPoints - 1)) {
        values.reserve(numPoints);
        for (std::size_t i = 0; i < numPoints; ++i) {
            values.push_back(function(minimum + static_cast<double>(i) / pointsPerUnit));
        }
    }

    [[nodiscard]] double operator()(double input) const noexcept {
        const double position = std::clamp((input - minimum) * pointsPerUnit, 0.0, lastPosition);
        const auto index = std::min(static_cast<std::size_t>(position), values.size() - 2);
        const double fraction = position - static_cast<double>(index);
        return values[index] + fraction * (values[index + 1] - values[index]);
    }

private:
    double minimum;
    double pointsPerUnit;
    double lastPosition;
    std::vector<double> values;
};

} // namespace valtor::engine
