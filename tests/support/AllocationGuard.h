#pragma once

namespace valtor::tests {

/// Counts memory allocations made with new on this thread while it is alive. On
/// Linux also those made with malloc, which some libraries use directly.
/// Use it around code that runs on the audio thread.
class AllocationGuard {
public:
    AllocationGuard() noexcept;
    ~AllocationGuard();
    AllocationGuard(const AllocationGuard&) = delete;
    AllocationGuard& operator=(const AllocationGuard&) = delete;
    AllocationGuard(AllocationGuard&&) = delete;
    AllocationGuard& operator=(AllocationGuard&&) = delete;

    [[nodiscard]] int allocationCount() const noexcept;
};

} // namespace valtor::tests
