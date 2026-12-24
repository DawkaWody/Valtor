#include "model/library/TextFile.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <random>
#include <system_error>

namespace valtor::model {

namespace {

constexpr std::uintmax_t maximumFileSize = std::uintmax_t{4} * 1024 * 1024;
/// Leaves room for an extension within the usual limit of 255 bytes.
constexpr std::size_t maximumNameLength = 120;

bool isReservedOnWindows(std::string_view name) {
    constexpr std::array<std::string_view, 4> devices{"con", "prn", "aux", "nul"};
    std::string base{name.substr(0, name.find('.'))};
    std::ranges::transform(base, base.begin(), [](unsigned char letter) {
        return static_cast<char>(std::tolower(letter));
    });
    const bool isNumberedPort = base.size() == 4 &&
                                (base.starts_with("com") || base.starts_with("lpt")) &&
                                std::isdigit(static_cast<unsigned char>(base.back())) != 0;
    return isNumberedPort || std::ranges::find(devices, base) != devices.end();
}

void shortenUtf8(std::string& text, std::size_t maximumLength) {
    if (text.size() <= maximumLength) {
        return;
    }
    // Continuation bytes look like 10xxxxxx. Never cut in front of one.
    std::size_t length = maximumLength;
    while (length > 0 && (static_cast<unsigned char>(text[length]) & 0xC0U) == 0x80U) {
        --length;
    }
    text.resize(length);
}

} // namespace

std::optional<std::string> readTextFile(const std::filesystem::path& file) {
    std::error_code error;
    const auto size = std::filesystem::file_size(file, error);
    if (error || size > maximumFileSize) {
        return std::nullopt;
    }
    std::ifstream stream{file, std::ios::binary};
    if (!stream) {
        return std::nullopt;
    }
    return std::string{std::istreambuf_iterator<char>{stream}, {}};
}

bool writeTextFile(const std::filesystem::path& file, std::string_view text) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    if (error) {
        return false;
    }
    // Several copies of Valtor may write at once, so each needs its own name.
    auto temporary = file;
    temporary += "." + std::to_string(std::random_device{}()) + ".tmp";
    {
        std::ofstream stream{temporary, std::ios::binary | std::ios::trunc};
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
        stream.close();
        if (!stream) {
            std::filesystem::remove(temporary, error);
            return false;
        }
    }
    std::filesystem::rename(temporary, file, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return false;
    }
    return true;
}

std::string safeFileName(std::string_view name) {
    constexpr std::string_view forbidden = "<>:\"/\\|?*";
    std::string result;
    for (const char letter : name) {
        const bool isControl = static_cast<unsigned char>(letter) < 0x20U;
        result += isControl || forbidden.find(letter) != std::string_view::npos ? '_' : letter;
    }
    shortenUtf8(result, maximumNameLength);
    // Windows drops dots and spaces at the end, and a dot in front hides a file on Linux.
    result.erase(result.find_last_not_of(" .") + 1);
    result.erase(0, std::min(result.find_first_not_of(" ."), result.size()));
    return isReservedOnWindows(result) ? "_" + result : result;
}

} // namespace valtor::model
