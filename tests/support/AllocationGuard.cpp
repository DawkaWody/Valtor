#include "tests/support/AllocationGuard.h"

#include <cstdlib>
#include <new>

namespace {

thread_local bool isCounting = false;
thread_local int count = 0;

} // namespace

#ifdef VALTOR_COUNT_MALLOC
// The linker sends every call of these functions in the test program here, and
// makes the originals available as __real_. It dictates the names.
// NOLINTBEGIN(bugprone-reserved-identifier,readability-identifier-naming)
extern "C" {
void* __real_malloc(std::size_t size);
void* __real_calloc(std::size_t number, std::size_t size);
void* __real_realloc(void* memory, std::size_t size);
void* __real_aligned_alloc(std::size_t alignment, std::size_t size);
int __real_posix_memalign(void** memory, std::size_t alignment, std::size_t size);

void* __wrap_malloc(std::size_t size) {
    count += isCounting ? 1 : 0;
    return __real_malloc(size);
}

void* __wrap_calloc(std::size_t number, std::size_t size) {
    count += isCounting ? 1 : 0;
    return __real_calloc(number, size);
}

void* __wrap_realloc(void* memory, std::size_t size) {
    count += isCounting ? 1 : 0;
    return __real_realloc(memory, size);
}

void* __wrap_aligned_alloc(std::size_t alignment, std::size_t size) {
    count += isCounting ? 1 : 0;
    return __real_aligned_alloc(alignment, size);
}

int __wrap_posix_memalign(void** memory, std::size_t alignment, std::size_t size) {
    count += isCounting ? 1 : 0;
    return __real_posix_memalign(memory, alignment, size);
}
}
// NOLINTEND(bugprone-reserved-identifier,readability-identifier-naming)
#endif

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
