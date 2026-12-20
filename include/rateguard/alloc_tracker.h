#pragma once
#include <cstddef>

namespace rg {

// Counts heap memory so we can measure how much memory an algorithm's state really uses.
// The counters only move if alloc_hooks.h is compiled into the program (see that file).
// Usage:  AllocTracker::reset();  ...do work...  AllocTracker::peakBytes();
class AllocTracker {
    class Counters {
    public:
        // constexpr constructor: the counters exist (as zeros) before any code runs,
        // so allocations made during program start-up are safe to count.
        constexpr Counters() : current(0), base(0), peak(0), count(0) {}
        long long current;  // bytes currently allocated (whole program)
        long long base;     // value of current when reset() was called
        long long peak;     // highest value of current since reset()
        long long count;    // number of allocations since reset()
    };

    static Counters& c() { static Counters counters; return counters; }

public:
    static void reset() { Counters& s = c(); s.base = s.current; s.peak = s.current; s.count = 0; }

    // Highest number of extra bytes that were alive at once since reset().
    static long long peakBytes() { return c().peak - c().base; }
    // Extra bytes alive right now compared with reset() (never negative).
    static long long liveBytes() { return c().current > c().base ? c().current - c().base : 0; }
    static long long allocCount() { return c().count; }

    static void onAlloc(std::size_t n) noexcept {
        Counters& s = c();
        s.current += static_cast<long long>(n);
        ++s.count;
        if (s.current > s.peak) s.peak = s.current;
    }
    static void onFree(std::size_t n) noexcept { c().current -= static_cast<long long>(n); }
};

}  // namespace rg