#include "model/variations/ControlRole.h"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::model {

namespace {

using Words = std::vector<std::string>;

constexpr std::array<std::string_view, 6> fixedWords{
    "level",
    "master",
    "output",
    "input",
    "pan",
    "polarity",
};
constexpr std::array<std::string_view, 5> carefulWords{
    "volume",
    "boost",
    "feedback",
    "resonance",
    "threshold",
};
constexpr std::array<std::string_view, 4> outputIds{"level", "outputLevel", "output", "master"};

/// Splits an id such as "microphone1Level" into "microphone", "1" and "level".
Words wordsOf(std::string_view id) {
    const auto isUpper = [](char letter) { return letter >= 'A' && letter <= 'Z'; };
    const auto isDigit = [](char letter) { return letter >= '0' && letter <= '9'; };
    Words words;
    char previous = '\0';
    for (const char letter : id) {
        if (words.empty() || isUpper(letter) || isDigit(letter) != isDigit(previous)) {
            words.emplace_back();
        }
        words.back() += isUpper(letter) ? static_cast<char>(letter - 'A' + 'a') : letter;
        previous = letter;
    }
    return words;
}

bool hasAnyOf(const Words& words, std::span<const std::string_view> wanted) {
    return std::ranges::any_of(words, [wanted](const std::string& word) {
        return std::ranges::find(wanted, word) != wanted.end();
    });
}

bool isOffOn(std::span<const std::string_view> choices) {
    return choices.size() == 2 && choices[0] == "Off" && choices[1] == "On";
}

} // namespace

ControlRole roleOf(const engine::UnitDescription& unit, const engine::ParameterDescription& knob) {
    const auto words = wordsOf(knob.id);
    if (knob.maximum <= knob.minimum || hasAnyOf(words, fixedWords)) {
        return ControlRole::fixed;
    }
    if (!knob.choices.empty()) {
        return isOffOn(knob.choices) ? ControlRole::onOff : ControlRole::choice;
    }
    if (unit.category == engine::UnitCategory::delay && knob.unitOfMeasure == "ms") {
        return ControlRole::echoTime;
    }
    return hasAnyOf(words, carefulWords) ? ControlRole::careful : ControlRole::shaping;
}

bool isOutputLevel(const engine::ParameterDescription& knob) {
    return knob.choices.empty() && std::ranges::find(outputIds, knob.id) != outputIds.end();
}

} // namespace valtor::model
