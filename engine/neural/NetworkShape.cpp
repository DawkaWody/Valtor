#include "engine/neural/NetworkShape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::engine {

namespace {

using Json = nlohmann::json;

struct Limits {
    int minimum;
    int maximum;
};

// Generous compared to real captures, which have up to 16 channels, 23 layers
// in a group, 16 samples in a kernel and a dilation of 512.
constexpr Limits channelLimits{.minimum = 1, .maximum = 64};
constexpr Limits kernelLimits{.minimum = 1, .maximum = 64};
constexpr Limits dilationLimits{.minimum = 1, .maximum = 4096};
constexpr Limits lstmLayerLimits{.minimum = 1, .maximum = 8};
constexpr Limits lstmSizeLimits{.minimum = 1, .maximum = 128};
constexpr std::size_t maximumGroups = 8;
constexpr std::size_t maximumLayers = 64;

/// Every weight is used once per sample, so their number is the work to do. The
/// usual large captures have about 14,000 and need a fifth of an older processor
/// core, so this is about where one core can't keep up.
constexpr std::size_t maximumWeights = 60'000;

/// Memory of earlier sound, in samples of all channels together. The usual large
/// captures need about 50,000.
constexpr std::size_t maximumHistory = 150'000;

constexpr double largestSlope = 10.0;

[[noreturn]] void refuse(FileProblem problem) {
    throw CaptureRefusal{problem};
}

void require(bool isGood, FileProblem problem) {
    if (!isGood) {
        refuse(problem);
    }
}

/// Nothing if the key is missing or empty.
const Json* optionalMember(const Json& object, const char* key) {
    require(object.is_object(), FileProblem::damaged);
    const auto entry = object.find(key);
    return entry == object.end() || entry->is_null() ? nullptr : &*entry;
}

int checkedNumber(const Json& value, Limits limits) {
    require(value.is_number_integer(), FileProblem::damaged);
    const double number = value.get<double>(); // Can't overflow, unlike an integer.
    require(number >= limits.minimum, FileProblem::damaged);
    require(number <= limits.maximum, FileProblem::tooDemanding);
    return static_cast<int>(number);
}

int numberOr(const Json& object, const char* key, int fallback, Limits limits) {
    const auto* const value = optionalMember(object, key);
    return value == nullptr ? fallback : checkedNumber(*value, limits);
}

bool flagOr(const Json& object, const char* key, bool fallback) {
    const auto* const value = optionalMember(object, key);
    if (value == nullptr) {
        return fallback;
    }
    require(value->is_boolean(), FileProblem::damaged);
    return value->get<bool>();
}

/// Refuses values other than the only one Valtor can play.
void requireOnly(const Json& object, const char* key, int expected) {
    const auto* const value = optionalMember(object, key);
    require(value == nullptr || *value == expected, FileProblem::unsupportedType);
}

/// An optional part that is absent, false, or an object that says it is inactive.
void requireInactive(const Json& object, const char* key) {
    const auto* const part = optionalMember(object, key);
    if (part == nullptr || (part->is_boolean() && !part->get<bool>())) {
        return;
    }
    const bool isInactive = part->is_object() && !flagOr(*part, "active", true);
    require(isInactive, FileProblem::unsupportedType);
}

Json checkedActivation(const Json& activation) {
    // Those of the library that need no more than the current value.
    constexpr std::array<std::string_view, 9> known{
        "Tanh",
        "Hardtanh",
        "Fasttanh",
        "ReLU",
        "LeakyReLU",
        "Sigmoid",
        "SiLU",
        "Hardswish",
        "Softsign",
    };
    const auto& type = activation.is_object() ? member(activation, "type") : activation;
    require(type.is_string(), FileProblem::damaged);
    const auto& name = type.get_ref<const std::string&>();
    require(std::ranges::find(known, name) != known.end(), FileProblem::unsupportedType);

    Json result{{"type", name}};
    if (name == "LeakyReLU") {
        constexpr double defaultSlope = 0.01;
        const auto* const slope =
            activation.is_object() ? optionalMember(activation, "negative_slope") : nullptr;
        require(slope == nullptr || slope->is_number(), FileProblem::damaged);
        const double value = slope == nullptr ? defaultSlope : slope->get<double>();
        require(std::abs(value) <= largestSlope, FileProblem::damaged);
        result["negative_slope"] = value;
    }
    return result;
}

/// One value for each layer, from a list or from one value for all of them.
const Json&
valueForLayer(const Json& group, const char* key, std::size_t layer, std::size_t numLayers) {
    const auto& values = member(group, key);
    if (!values.is_array()) {
        return values;
    }
    require(values.size() == numLayers, FileProblem::damaged);
    return values[layer];
}

/// Whether a second half of the channels controls the volume of the first.
bool isGated(const Json& group, std::size_t layer, std::size_t numLayers) {
    if (optionalMember(group, "gating_mode") == nullptr) {
        return flagOr(group, "gated", false);
    }
    const auto& mode = valueForLayer(group, "gating_mode", layer, numLayers);
    require(mode == "none" || mode == "gated", FileProblem::unsupportedType);
    return mode == "gated";
}

Json checkedGate(const Json& group, std::size_t layer, std::size_t numLayers) {
    if (optionalMember(group, "secondary_activation") == nullptr) {
        return "Sigmoid";
    }
    return checkedActivation(valueForLayer(group, "secondary_activation", layer, numLayers));
}

struct GroupHead {
    int size;
    int kernelSize;
    int dilation;
    bool hasBias;
};

GroupHead checkedHead(const Json& group) {
    if (const auto* const head = optionalMember(group, "head")) {
        return {
            .size = checkedNumber(member(*head, "out_channels"), channelLimits),
            .kernelSize = checkedNumber(member(*head, "kernel_size"), kernelLimits),
            .dilation = numberOr(*head, "head_dilation", 1, dilationLimits),
            .hasBias = flagOr(*head, "bias", false),
        };
    }
    return {
        .size = checkedNumber(member(group, "head_size"), channelLimits),
        .kernelSize = 1,
        .dilation = 1,
        .hasBias = flagOr(group, "head_bias", false),
    };
}

void requirePlainGroup(const Json& group) {
    for (const char* const part :
         {"head1x1",
          "conv_pre_film",
          "conv_post_film",
          "input_mixin_pre_film",
          "input_mixin_post_film",
          "activation_pre_film",
          "activation_post_film",
          "layer1x1_post_film",
          "head1x1_post_film"}) {
        requireInactive(group, part);
    }
    requireOnly(group, "groups_input", 1);
    requireOnly(group, "groups_input_mixin", 1);
    requireOnly(group, "condition_size", 1);
    if (const auto* const layer1x1 = optionalMember(group, "layer1x1")) {
        require(flagOr(*layer1x1, "active", true), FileProblem::unsupportedType);
        requireOnly(*layer1x1, "groups", 1);
    }
    // Some files can also be played with fewer channels. Valtor always uses all.
    if (const auto* const slimmable = optionalMember(group, "slimmable")) {
        const auto* const method = optionalMember(*slimmable, "method");
        const bool isKnown = method != nullptr && *method == "slice_channels_uniform";
        require(isKnown, FileProblem::unsupportedType);
    }
}

/// Checks the groups of layers in a WaveNet one after the other.
class WaveNetChecker {
public:
    void add(const Json& group) {
        requirePlainGroup(group);
        const int channels = checkedNumber(member(group, "channels"), channelLimits);
        const int bottleneck = numberOr(group, "bottleneck", channels, channelLimits);
        const auto head = checkedHead(group);
        const bool isFirst = groups.empty();
        const int inputSize = checkedNumber(member(group, "input_size"), channelLimits);
        require(inputSize == (isFirst ? 1 : previousChannels), FileProblem::damaged);
        // The library adds up both without checking that they have the same size.
        require(isFirst || bottleneck == previousHeadSize, FileProblem::damaged);
        require(isFirst || channels == previousHeadSize, FileProblem::damaged);

        groups.push_back({
            {"input_size", inputSize},
            {"condition_size", 1},
            {"channels", channels},
            {"bottleneck", bottleneck},
            {"layer1x1", {{"active", true}, {"groups", 1}}},
            {"head",
             {
                 {"out_channels", head.size},
                 {"kernel_size", head.kernelSize},
                 {"head_dilation", head.dilation},
                 {"bias", head.hasBias},
             }},
        });
        count(inputSize, channels, 1, false);
        addLayers(group, channels, bottleneck);
        count(bottleneck, head.size, head.kernelSize, head.hasBias);
        remember(bottleneck, head.kernelSize, head.dilation);

        previousChannels = channels;
        previousHeadSize = head.size;
    }

    [[nodiscard]] NetworkShape finish() && {
        require(previousHeadSize == 1, FileProblem::unsupportedType);
        // The real scale is the last weight.
        return {
            .config = {{"layers", std::move(groups)}, {"head_scale", 1.0}},
            .numWeights = numWeights + 1,
        };
    }

private:
    void addLayers(const Json& group, int channels, int bottleneck) {
        const auto& dilations = member(group, "dilations");
        require(dilations.is_array() && !dilations.empty(), FileProblem::damaged);
        const std::size_t numLayers = dilations.size();
        require(numLayers <= maximumLayers, FileProblem::tooDemanding);
        const bool hasSizes = optionalMember(group, "kernel_sizes") != nullptr;
        const char* const sizeKey = hasSizes ? "kernel_sizes" : "kernel_size";

        auto& result = groups.back();
        for (std::size_t i = 0; i < numLayers; ++i) {
            const int dilation = checkedNumber(dilations[i], dilationLimits);
            const int kernelSize =
                checkedNumber(valueForLayer(group, sizeKey, i, numLayers), kernelLimits);
            const bool gated = isGated(group, i, numLayers);
            result["dilations"].push_back(dilation);
            result["kernel_sizes"].push_back(kernelSize);
            result["activation"].push_back(
                checkedActivation(valueForLayer(group, "activation", i, numLayers))
            );
            result["gating_mode"].push_back(gated ? "gated" : "none");
            result["secondary_activation"].push_back(
                gated ? checkedGate(group, i, numLayers) : Json{}
            );

            const int outputs = gated ? 2 * bottleneck : bottleneck;
            count(channels, outputs, kernelSize, true);
            count(1, outputs, 1, false);
            count(bottleneck, channels, 1, true);
            remember(channels, kernelSize, dilation);
        }
    }

    /// Adds the weights of one convolution.
    void count(int inputs, int outputs, int kernelSize, bool hasBias) {
        const int weightsPerOutput = inputs * kernelSize + (hasBias ? 1 : 0);
        numWeights += static_cast<std::size_t>(outputs * weightsPerOutput);
        require(numWeights <= maximumWeights, FileProblem::tooDemanding);
    }

    /// Adds the earlier sound that one convolution looks back at.
    void remember(int channels, int kernelSize, int dilation) {
        history += static_cast<std::size_t>(channels * (kernelSize - 1) * dilation);
        require(history <= maximumHistory, FileProblem::tooDemanding);
    }

    Json groups = Json::array();
    std::size_t numWeights = 0;
    std::size_t history = 0;
    int previousChannels = 0;
    int previousHeadSize = 0;
};

} // namespace

const nlohmann::json& member(const nlohmann::json& object, const char* key) {
    const auto* const value = optionalMember(object, key);
    require(value != nullptr, FileProblem::damaged);
    return *value;
}

NetworkShape checkedWaveNetShape(const nlohmann::json& config) {
    for (const char* const part : {"head", "condition_dsp"}) {
        require(optionalMember(config, part) == nullptr, FileProblem::unsupportedType);
    }
    requireOnly(config, "in_channels", 1);
    const auto& groups = member(config, "layers");
    require(groups.is_array() && !groups.empty(), FileProblem::damaged);
    require(groups.size() <= maximumGroups, FileProblem::tooDemanding);

    WaveNetChecker checker;
    for (const auto& group : groups) {
        checker.add(group);
    }
    return std::move(checker).finish();
}

NetworkShape checkedLstmShape(const nlohmann::json& config) {
    for (const char* const key : {"input_size", "in_channels", "out_channels"}) {
        requireOnly(config, key, 1);
    }
    const int numLayers = checkedNumber(member(config, "num_layers"), lstmLayerLimits);
    const int size = checkedNumber(member(config, "hidden_size"), lstmSizeLimits);

    int numWeights = 0;
    for (int i = 0; i < numLayers; ++i) {
        const int inputs = (i == 0 ? 1 : size) + size;
        // Four gates with their biases, and the two values it starts with.
        numWeights += 4 * size * (inputs + 1) + 2 * size;
    }
    numWeights += size + 1;
    const auto total = static_cast<std::size_t>(numWeights);
    require(total <= maximumWeights, FileProblem::tooDemanding);
    return {
        .config = {{"input_size", 1}, {"num_layers", numLayers}, {"hidden_size", size}},
        .numWeights = total,
    };
}

} // namespace valtor::engine
