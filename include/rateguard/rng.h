#pragma once
#include <cstdint>

namespace rg {

// Small deterministic random generator (SplitMix64).
// We do NOT use std::mt19937 + std::uniform_int_distribution because the standard does not
// specify the distribution's algorithm: the same seed could give different workloads on
// different compilers. This class gives identical numbers everywhere.
class Rng {
    uint64_t state_;
public:
    explicit Rng(uint64_t seed) : state_(seed) {}

    uint64_t next() {
        uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

    // Uniform integer in [0, n). Returns 0 for n == 0 instead of dividing by zero.
    uint64_t uniform(uint64_t n) { return n == 0 ? 0 : next() % n; }

    // Uniform double in [0, 1).
    double uniform01() { return static_cast<double>(next() >> 11) / 9007199254740992.0; }
};

}  // namespace rg