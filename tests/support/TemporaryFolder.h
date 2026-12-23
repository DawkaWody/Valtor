#pragma once

#include <filesystem>
#include <random>
#include <string>
#include <system_error>

namespace valtor::tests {

/// A new, empty folder that is deleted with everything in it at the end of a test.
class TemporaryFolder {
public:
    TemporaryFolder() {
        // Truly random, because tests may run at the same time in several processes.
        std::random_device random;
        do {
            folder = std::filesystem::temp_directory_path() /
                     ("valtor-test-" + std::to_string(random()) + std::to_string(random()));
        } while (!std::filesystem::create_directory(folder));
    }

    ~TemporaryFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
    }

    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;
    TemporaryFolder(TemporaryFolder&&) = delete;
    TemporaryFolder& operator=(TemporaryFolder&&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return folder; }

private:
    std::filesystem::path folder;
};

} // namespace valtor::tests
