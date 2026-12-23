#include "tests/support/AllocationGuard.h"

#include <cstdlib>
#include <new>

namespace {

thread_local bool isCounting = false;
thread_local int count = 0;

} // namespace

// All ordinary forms are replaced together, so that memory is always released by
// the counterpart of the function that allocated it.
void* operator new(std::size_t size, const std::nothrow_t& /*tag*/) noexcept {
    if (isCounting) {
        ++count;
    }
    return std::malloc(size == 0 ? 1 : size);
}

void* operator new(std::size_t size) {
    if (void* memory = operator new(size, std::nothrow)) {
        return memory;
    }
    throw std::bad_alloc{};
}

void* operator new[](std::size_t size) {
    return operator new(size);
}

void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept {
    return operator new(size, tag);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t /*size*/) noexcept {
    std::free(memory);
}

void operator delete(void* memory, const std::nothrow_t& /*tag*/) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t /*size*/) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, const std::nothrow_t& /*tag*/) noexcept {
    std::free(memory);
}

namespace valtor::tests {

AllocationGuard::AllocationGuard() noexcept {
    count = 0;
    isCounting = true;
}

AllocationGuard::~AllocationGuard() {
    isCounting = false;
}

int AllocationGuard::allocationCount() const noexcept {
    return count;
}

} // namespace valtor::tests
