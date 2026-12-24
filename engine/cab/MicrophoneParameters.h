#pragma once

#include <array>
#include <cstddef>
#include <string_view>

/// The knobs and switches of a cabinet's movable microphones. The interface
/// finds them by these ids, whatever else a cabinet has. Presets store the ids,
/// so they never change.
namespace valtor::engine::microphone_ids {

struct MicrophoneIds {
    std::string_view on;
    std::string_view kind;
    std::string_view position;
    std::string_view distance;
    std::string_view level;
    std::string_view pan;
    std::string_view polarity;
};

inline constexpr std::array microphones{
    MicrophoneIds{
        .on = "microphone1On",
        .kind = "microphone1Type",
        .position = "microphone1Position",
        .distance = "microphone1Distance",
        .level = "microphone1Level",
        .pan = "microphone1Pan",
        .polarity = "microphone1Polarity",
    },
    MicrophoneIds{
        .on = "microphone2On",
        .kind = "microphone2Type",
        .position = "microphone2Position",
        .distance = "microphone2Distance",
        .level = "microphone2Level",
        .pan = "microphone2Pan",
        .polarity = "microphone2Polarity",
    },
};

inline constexpr std::string_view linedUp = "microphonesLinedUp";

/// True for all of the above, but not for a cabinet's other controls.
[[nodiscard]] constexpr bool isMicrophoneId(std::string_view id) noexcept {
    return id.starts_with("microphone");
}

} // namespace valtor::engine::microphone_ids
