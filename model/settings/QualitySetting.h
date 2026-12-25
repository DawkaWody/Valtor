#pragma once

#include "engine/core/Quality.h"

#include <atomic>
#include <filesystem>
#include <optional>

namespace valtor::model {

/// The quality for playing and for exporting. It depends on the computer and not
/// on the sound, so it is kept in a file of its own and never in a rig, a preset
/// or a DAW project.
class QualitySetting {
public:
    /// Nothing means that an export sounds the same as playing.
    using ExportQuality = std::optional<engine::Quality>;

    /// Reads the file. Whatever is missing or damaged gets its default.
    explicit QualitySetting(std::filesystem::path settingFile);

    /// Any thread.
    [[nodiscard]] engine::Quality forPlaying() const noexcept { return playing.load(); }

    /// Any thread.
    [[nodiscard]] ExportQuality forExport() const noexcept { return exporting.load(); }

    /// Any thread. The quality to use now.
    [[nodiscard]] engine::Quality current(bool isExporting) const noexcept {
        return isExporting ? forExport().value_or(forPlaying()) : forPlaying();
    }

    /// These take effect at once. They return false if the choice can't be saved
    /// for the next start.
    [[nodiscard]] bool chooseForPlaying(engine::Quality quality);
    [[nodiscard]] bool chooseForExport(ExportQuality quality);

private:
    std::filesystem::path file;
    std::atomic<engine::Quality> playing{engine::Quality::normal};
    std::atomic<ExportQuality> exporting{ExportQuality{}};
    static_assert(std::atomic<ExportQuality>::is_always_lock_free);
};

} // namespace valtor::model
