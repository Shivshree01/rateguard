#pragma once
// Replaces the global operator new/delete so every heap allocation is reported to AllocTracker.
// INCLUDE THIS IN EXACTLY ONE .cpp FILE PER PROGRAM (it defines functions, not just declares them).
// Each block gets a small hidden header that remembers its size, so delete knows how much to subtract.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include "alloc_tracker.h"

namespace rg_detail {

constexpr std::size_t kHeader = 16;  // keeps returned pointers 16-byte aligned

inline void* trackedAlloc(std::size_t n) noexcept {
    if (n > SIZE_MAX - kHeader) return nullptr;  // n + kHeader would wrap around to a tiny block
    void* raw = std::malloc(n + kHeader);
    if (!raw) return nullptr;
    *static_cast<std::size_t*>(raw) = n;
    rg::AllocTracker::onAlloc(n);
    return static_cast<char*>(raw) + kHeader;
}

inline void trackedFree(void* p) noexcept {
    if (!p) return;
    // Step back to the hidden header. Done through an integer so compilers do not try to reason
    // about the bytes before the pointer they were handed (our own allocator put them there).
    void* raw = reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(p) - kHeader);
    rg::AllocTracker::onFree(*static_cast<std::size_t*>(raw));
    std::free(raw);
}

}  // namespace rg_detail

void* operator new(std::size_t n) {
    void* p = rg_detail::trackedAlloc(n);
    if (!p) throw std::bad_alloc();
    return p;
}
void* operator new[](std::size_t n) {
    void* p = rg_detail::trackedAlloc(n);
    if (!p) throw std::bad_alloc();
    return p;
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return rg_detail::trackedAlloc(n); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return rg_detail::trackedAlloc(n); }

void operator delete(void* p) noexcept { rg_detail::trackedFree(p); }
void operator delete[](void* p) noexcept { rg_detail::trackedFree(p); }
void operator delete(void* p, std::size_t) noexcept { rg_detail::trackedFree(p); }
void operator delete[](void* p, std::size_t) noexcept { rg_detail::trackedFree(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { rg_detail::trackedFree(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { rg_detail::trackedFree(p); }