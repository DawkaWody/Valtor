#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <optional>

namespace valtor::standalone {

/// Hands commands from the interface thread to the audio thread without locks.
template <typename Command>
class CommandQueue {
public:
    /// Interface thread. Returns false if the audio thread doesn't keep up.
    bool push(Command command) noexcept {
        const auto end = written.load(std::memory_order_relaxed);
        if (end - taken.load(std::memory_order_acquire) == commands.size()) {
            return false;
        }
        commands[end % commands.size()] = command;
        written.store(end + 1, std::memory_order_release);
        return true;
    }

    /// Audio thread. The oldest command, which stays in the queue.
    [[nodiscard]] std::optional<Command> front() const noexcept {
        const auto start = taken.load(std::memory_order_relaxed);
        if (start == written.load(std::memory_order_acquire)) {
            return std::nullopt;
        }
        return commands[start % commands.size()];
    }

    /// Audio thread. Removes the oldest command, which must exist.
    void pop() noexcept {
        taken.store(taken.load(std::memory_order_relaxed) + 1, std::memory_order_release);
    }

private:
    static_assert(std::atomic<std::size_t>::is_always_lock_free);

    std::array<Command, 16> commands{};
    std::atomic<std::size_t> written{0};
    std::atomic<std::size_t> taken{0};
};

} // namespace valtor::standalone
