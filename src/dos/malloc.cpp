// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The memory functions of C for DOS. They replace those of the C library in
// all the code of a program. dos/block_heap.h tells why.
#include <cerrno>
#include <cstddef>
#include <cstring>

#include <unistd.h>

#include "dos/block_heap.h"

namespace {

static_assert(solidvnc::dos::BlockHeap::kAlignment >= alignof(std::max_align_t));
static_assert(solidvnc::dos::BlockHeap::kAlignment >= __STDCPP_DEFAULT_NEW_ALIGNMENT__);

/**
 * Get memory from DOS.
 * @param size  The number of bytes.
 */
void* grow(std::size_t size) {
    void* const memory = ::sbrk(static_cast<std::ptrdiff_t>(size));
    return memory == reinterpret_cast<void*>(-1) ? nullptr : memory;
}

// This object has no constructor code, because the functions are necessary
// before the first constructor of the program.
constinit solidvnc::dos::BlockHeap heap(grow);

/**
 * Set the error code if there is no memory.
 * @param memory  The result of an allocation.
 */
void* checked(void* memory) {
    if (memory == nullptr) errno = ENOMEM;
    return memory;
}

}  // namespace

extern "C" {

void* malloc(std::size_t size) { return checked(heap.allocate(size)); }

void free(void* memory) { heap.release(memory); }

void* realloc(void* memory, std::size_t size) {
    if (size != 0 || memory == nullptr) return checked(heap.resize(memory, size));
    heap.release(memory);
    return nullptr;
}

void* calloc(std::size_t count, std::size_t size) {
    std::size_t bytes = 0;
    if (__builtin_mul_overflow(count, size, &bytes)) return checked(nullptr);
    void* const memory = malloc(bytes);
    return memory == nullptr ? nullptr : std::memset(memory, 0, bytes);
}

void* aligned_alloc(std::size_t alignment, std::size_t size) { return checked(heap.allocate(size, alignment)); }

void* memalign(std::size_t alignment, std::size_t size) { return aligned_alloc(alignment, size); }

int posix_memalign(void** memory, std::size_t alignment, std::size_t size) {
    *memory = heap.allocate(size, alignment);
    return *memory == nullptr ? ENOMEM : 0;
}

std::size_t malloc_usable_size(void* memory) {
    return memory == nullptr ? 0 : solidvnc::dos::BlockHeap::capacity(memory);
}

}  // extern "C"
