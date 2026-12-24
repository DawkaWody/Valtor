#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace valtor::tests {

/// Makes small captures by calculation, so that no real ones are needed.
class CaptureBuilder {
public:
    using Json = nlohmann::json;

    /// One neuron whose output is `slope * activation(gain * input + bias) + offset`.
    struct Neuron {
        std::string activation;
        float gain = 1.0F;
        float bias = 0.0F;
        float slope = 1.0F;
        float offset = 0.0F;
    };

    static Json neuron(const Neuron& neuron) {
        // Order: input, convolution and its bias, direct input, output to the
        // next layer and its bias, output to the head and its bias, scale.
        return file(
            "WaveNet",
            {
                {"layers", {group(1, 1, 1, neuron.activation, {1}, true)}},
                {"head", nullptr},
                {"head_scale", 1.0},
            },
            {1.0F, neuron.gain, neuron.bias, 0.0F, 0.0F, 0.0F, neuron.slope, neuron.offset, 1.0F}
        );
    }

    /// Plays its input unchanged.
    static Json identity() {
        constexpr float bias = 8.0F; // Keeps the neuron in its straight part.
        return neuron({.activation = "ReLU", .bias = bias, .offset = -bias});
    }

    static Json distortion(float gain) { return neuron({.activation = "Tanh", .gain = gain}); }

    /// The shape of the most common captures, with random weights.
    static Json standardWaveNet() {
        const std::vector dilations{1, 2, 4, 8, 16, 32, 64, 128, 256, 512};
        auto second = group(16, 8, 1, "Tanh", dilations, true);
        second["kernel_size"] = 3;
        auto first = group(1, 16, 8, "Tanh", dilations, false);
        first["kernel_size"] = 3;
        constexpr std::size_t numWeights = 13802; // As in published captures.
        return file(
            "WaveNet",
            {{"layers", {first, second}}, {"head", nullptr}, {"head_scale", 0.02}},
            randomWeights(numWeights)
        );
    }

    /// The shape of the newer "A2" captures, which the library plays with
    /// special code.
    static Json a2WaveNet(int channels, std::size_t numWeights) {
        const Json inactive{{"active", false}, {"shift", true}, {"groups", 1}};
        const std::vector sizes{6, 6, 6,  6,  6, 6, 6, 6, 6, 6, 6, 6,
                                6, 6, 15, 15, 6, 6, 6, 6, 6, 6, 6};
        const std::vector dilations{1,   3,   7, 17, 41, 101, 239, 1,  3,  7,   17, 41,
                                    101, 239, 1, 13, 1,  3,   7,   17, 41, 101, 239};
        const std::vector<Json> activations(
            sizes.size(), {{"type", "LeakyReLU"}, {"negative_slope", 0.01}}
        );
        const Json layers{
            {"input_size", 1},
            {"condition_size", 1},
            {"channels", channels},
            {"bottleneck", channels},
            {"kernel_sizes", sizes},
            {"dilations", dilations},
            {"activation", activations},
            {"gating_mode", std::vector<std::string>(sizes.size(), "none")},
            {"secondary_activation", std::vector<Json>(sizes.size())},
            {"head", {{"out_channels", 1}, {"kernel_size", 16}, {"bias", true}}},
            {"head1x1", {{"active", false}, {"out_channels", 1}, {"groups", 1}}},
            {"layer1x1", {{"active", true}, {"groups", 1}}},
            {"conv_pre_film", inactive},
        };
        auto result = file(
            "WaveNet",
            {{"layers", Json::array({layers})}, {"head", nullptr}, {"head_scale", 0.01}},
            randomWeights(numWeights)
        );
        result["version"] = "0.7.0";
        return result;
    }

    static Json fullA2() { return a2WaveNet(8, 12146); }

    static Json liteA2() { return a2WaveNet(3, 1871); }

    static Json gatedWaveNet() {
        auto layers = group(1, 4, 1, "Tanh", {1, 2, 4}, true);
        layers["gated"] = true;
        layers["kernel_size"] = 2;
        // Input 4, layers of 72 + 8 + 20 weights, head 5, scale 1.
        constexpr std::size_t numWeights = 4 + 3 * 100 + 5 + 1;
        return file(
            "WaveNet",
            {{"layers", Json::array({layers})}, {"head", nullptr}, {"head_scale", 0.1}},
            randomWeights(numWeights)
        );
    }

    static Json lstm() {
        constexpr std::size_t numWeights = 70; // As in a published example.
        return file(
            "LSTM",
            {{"input_size", 1}, {"hidden_size", 3}, {"num_layers", 1}},
            randomWeights(numWeights)
        );
    }

    /// Several sizes of one capture in one file.
    static Json container(const Json& small, const Json& large) {
        const auto sizes = Json::array(
            {{{"max_value", 0.5}, {"model", small}}, {{"max_value", 1.0}, {"model", large}}}
        );
        auto result = file("SlimmableContainer", {{"submodels", sizes}}, {});
        result["version"] = "0.7.0";
        return result;
    }

    static std::filesystem::path
    write(const Json& capture, const std::filesystem::path& folder, const std::string& name) {
        return writeText(capture.dump(), folder, name);
    }

    static std::filesystem::path writeText(
        const std::string& text, const std::filesystem::path& folder, const std::string& name
    ) {
        const auto path = folder / name;
        std::ofstream{path, std::ios::binary} << text;
        return path;
    }

private:
    static Json file(const std::string& type, Json config, const std::vector<float>& weights) {
        return {
            {"version", "0.5.4"},
            {"architecture", type},
            {"config", std::move(config)},
            {"weights", weights},
            {"sample_rate", 48000},
        };
    }

    static Json group(
        int inputSize,
        int channels,
        int headSize,
        const std::string& activation,
        const std::vector<int>& dilations,
        bool hasHeadBias
    ) {
        return {
            {"input_size", inputSize},
            {"condition_size", 1},
            {"channels", channels},
            {"head_size", headSize},
            {"kernel_size", 1},
            {"dilations", dilations},
            {"activation", activation},
            {"gated", false},
            {"head_bias", hasHeadBias},
        };
    }

    static std::vector<float> randomWeights(std::size_t count) {
        std::mt19937 random{1};
        std::uniform_real_distribution<float> range{-0.3F, 0.3F};
        std::vector<float> weights(count);
        for (float& weight : weights) {
            weight = range(random);
        }
        return weights;
    }
};

} // namespace valtor::tests
