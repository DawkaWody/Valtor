#pragma once

#include <atomic>

namespace valtor::engine {

/// The number of scenes in a rig.
inline constexpr int numScenes = 8;

/// Which scene of a rig plays, shared by all its units. Scenes that were never
/// used are empty and can't be selected. The first scene is always in use.
///
/// Every function may be called from any thread, including the audio thread.
class SceneSelection {
public:
    [[nodiscard]] int selected() const noexcept { return current.load(std::memory_order_acquire); }

    /// Returns false and changes nothing if the scene is empty or doesn't exist.
    bool select(int scene) noexcept {
        if (!isUsed(scene)) {
            return false;
        }
        current.store(scene, std::memory_order_release);
        return true;
    }

    [[nodiscard]] bool isUsed(int scene) const noexcept {
        return scene >= 0 && scene < numScenes &&
               (used.load(std::memory_order_acquire) & bitOf(scene)) != 0;
    }

    /// Give every unit its settings for a scene before it becomes used.
    void setUsed(int scene, bool shouldBeUsed) noexcept {
        if (shouldBeUsed) {
            used.fetch_or(bitOf(scene), std::memory_order_release);
        } else {
            used.fetch_and(~bitOf(scene), std::memory_order_release);
        }
    }

private:
    [[nodiscard]] static constexpr unsigned bitOf(int scene) noexcept {
        return 1U << static_cast<unsigned>(scene);
    }

    std::atomic<int> current{0};
    std::atomic<unsigned> used{bitOf(0)};
};

} // namespace valtor::engine
