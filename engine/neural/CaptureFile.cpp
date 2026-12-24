#include "engine/neural/CaptureFile.h"

#include "engine/neural/NetworkShape.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <fstream>
#include <sstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace valtor::engine {

namespace {

using Json = nlohmann::json;

/// Real captures are far below 1 MB. Reading needs many times the file's size.
constexpr std::uintmax_t maximumFileSize = 8'000'000;
constexpr int maximumDepth = 32;

/// Very old files don't state their rate, but all were made at this one.
constexpr int defaultSampleRate = 48000;
constexpr double minimumSampleRate = 16000.0;
constexpr double maximumSampleRate = 192000.0;

/// Beyond this, a stated loudness is a mistake.
constexpr double quietestLoudnessDb = -60.0;
constexpr double loudestLoudnessDb = 10.0;

/// Keeps every calculation within what a float can hold.
constexpr double largestWeight = 1.0e4;

std::string readText(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        throw CaptureRefusal{FileProblem::unreadable};
    }
    const auto size = std::filesystem::file_size(file, error);
    if (error) {
        throw CaptureRefusal{FileProblem::unreadable};
    }
    if (size > maximumFileSize) {
        throw CaptureRefusal{FileProblem::tooLarge};
    }
    std::ifstream stream{file, std::ios::binary};
    std::string text(static_cast<std::size_t>(size), '\0');
    if (!stream.read(text.data(), static_cast<std::streamsize>(size))) {
        throw CaptureRefusal{FileProblem::unreadable};
    }
    return text;
}

Json parse(const std::string& text) {
    const auto checkDepth = [](int depth, Json::parse_event_t /*event*/, Json& /*parsed*/) {
        if (depth > maximumDepth) {
            throw CaptureRefusal{FileProblem::damaged};
        }
        return true;
    };
    return Json::parse(text, checkDepth);
}

/// The first released format was 0.5.0. Formats up to 0.7 are known.
void checkVersion(const Json& network) {
    const auto version = network.find("version");
    if (version == network.end() || !version->is_string()) {
        throw CaptureRefusal{FileProblem::damaged};
    }
    std::istringstream text{version->get<std::string>()};
    int major = -1;
    int minor = -1;
    char dot = '\0';
    if (!(text >> major >> dot >> minor) || dot != '.' || major < 0 || minor < 0) {
        throw CaptureRefusal{FileProblem::damaged};
    }
    constexpr int oldestMinor = 5;
    constexpr int newestMinor = 7;
    if (major > 0 || minor > newestMinor) {
        throw CaptureRefusal{FileProblem::madeByNewerVersion};
    }
    if (minor < oldestMinor) {
        throw CaptureRefusal{FileProblem::unsupportedType};
    }
}

std::string_view architecture(const Json& network) {
    const auto name = network.find("architecture");
    if (name == network.end() || !name->is_string()) {
        throw CaptureRefusal{FileProblem::damaged};
    }
    return name->get_ref<const std::string&>();
}

/// A container holds the same capture in several sizes, smallest first.
const Json* largestNetwork(const Json& file) {
    if (architecture(file) != "SlimmableContainer") {
        return &file;
    }
    const auto& sizes = member(member(file, "config"), "submodels");
    if (!sizes.is_array() || sizes.empty()) {
        throw CaptureRefusal{FileProblem::damaged};
    }
    const auto& network = member(sizes.back(), "model");
    checkVersion(network);
    return &network;
}

int readSampleRate(const Json& file, const Json& network) {
    for (const auto* source : {&network, &file}) {
        const auto rate = source->find("sample_rate");
        if (rate == source->end() || rate->is_null()) {
            continue;
        }
        const double value = rate->is_number() ? rate->get<double>() : 0.0;
        const bool isUsable =
            value >= minimumSampleRate && value <= maximumSampleRate && value == std::floor(value);
        if (!isUsable) {
            throw CaptureRefusal{FileProblem::unsupportedSampleRate};
        }
        return static_cast<int>(value);
    }
    return defaultSampleRate;
}

std::vector<float> readWeights(const Json& network, std::size_t expected) {
    const auto& values = member(network, "weights");
    if (!values.is_array() || values.size() != expected) {
        throw CaptureRefusal{FileProblem::damaged};
    }
    std::vector<float> weights;
    weights.reserve(expected);
    for (const auto& value : values) {
        const double weight = value.is_number() ? value.get<double>() : 2.0 * largestWeight;
        if (std::abs(weight) > largestWeight) {
            throw CaptureRefusal{FileProblem::damaged};
        }
        weights.push_back(static_cast<float>(weight));
    }
    return weights;
}

/// Metadata is only a help, so anything strange in it is ignored.
const Json* metadata(const Json& file, const Json& network, const char* key) {
    for (const auto* source : {&file, &network}) {
        const auto all = source->find("metadata");
        if (all == source->end() || !all->is_object()) {
            continue;
        }
        if (const auto entry = all->find(key); entry != all->end() && !entry->is_null()) {
            return &*entry;
        }
    }
    return nullptr;
}

std::optional<float> readLoudness(const Json& file, const Json& network) {
    const auto* const loudness = metadata(file, network, "loudness");
    if (loudness == nullptr || !loudness->is_number()) {
        return std::nullopt;
    }
    const double value = loudness->get<double>();
    if (value < quietestLoudnessDb || value > loudestLoudnessDb) {
        return std::nullopt;
    }
    return static_cast<float>(value);
}

CapturedGear readGear(const Json& file, const Json& network) {
    constexpr std::array gearTypes{
        std::pair{"amp", CapturedGear::amp},
        std::pair{"preamp", CapturedGear::amp},
        std::pair{"pedal_amp", CapturedGear::amp},
        std::pair{"amp_cab", CapturedGear::ampWithCabinet},
        std::pair{"amp_pedal_cab", CapturedGear::ampWithCabinet},
        std::pair{"pedal", CapturedGear::pedal},
    };
    const auto* const gear = metadata(file, network, "gear_type");
    if (gear == nullptr || !gear->is_string()) {
        return CapturedGear::unknown;
    }
    for (const auto& [name, type] : gearTypes) {
        if (gear->get_ref<const std::string&>() == name) {
            return type;
        }
    }
    return CapturedGear::unknown;
}

Capture readChecked(const std::filesystem::path& path) {
    const auto file = parse(readText(path));
    if (!file.is_object()) {
        throw CaptureRefusal{FileProblem::damaged};
    }
    checkVersion(file);
    const auto& network = *largestNetwork(file);

    const auto type = architecture(network);
    const auto& config = member(network, "config");
    if (type != "WaveNet" && type != "LSTM") {
        throw CaptureRefusal{FileProblem::unsupportedType};
    }
    const bool isWaveNet = type == "WaveNet";
    const auto shape = isWaveNet ? checkedWaveNetShape(config) : checkedLstmShape(config);
    return {
        .type = isWaveNet ? NetworkType::waveNet : NetworkType::lstm,
        .shape = shape.config.dump(),
        .weights = readWeights(network, shape.numWeights),
        .sampleRate = readSampleRate(file, network),
        .loudnessDb = readLoudness(file, network),
        .gear = readGear(file, network),
    };
}

} // namespace

std::variant<Capture, FileProblem> readCapture(const std::filesystem::path& file) {
    try {
        return readChecked(file);
    } catch (const CaptureRefusal& refusal) {
        return refusal.problem;
    } catch (const std::exception&) {
        return FileProblem::damaged; // Not JSON, or not enough memory for it.
    }
}

} // namespace valtor::engine
