#pragma once
#include <cstddef>
#include <string>
#include "limiter.h"
#include "workload.h"

namespace rg {

// Outcome of replaying one workload through one algorithm.
class SimResult {
    std::string algorithm_;
    std::size_t allowed_;
    std::size_t rejected_;
    std::size_t unknown_;
public:
    SimResult(std::string algorithm, std::size_t allowed, std::size_t rejected, std::size_t unknown)
        : algorithm_(std::move(algorithm)), allowed_(allowed), rejected_(rejected), unknown_(unknown) {}

    const std::string& algorithm() const { return algorithm_; }
    std::size_t allowed() const { return allowed_; }
    std::size_t rejected() const { return rejected_; }
    std::size_t unknown() const { return unknown_; }
    std::size_t total() const { return allowed_ + rejected_ + unknown_; }
    double allowedPercent() const { return total() ? 100.0 * static_cast<double>(allowed_) / static_cast<double>(total()) : 0.0; }
    double rejectedPercent() const { return total() ? 100.0 * static_cast<double>(rejected_) / static_cast<double>(total()) : 0.0; }
};

class Simulator {
public:
    // Replays every request, in order, through the limiter and tallies the decisions.
    static SimResult run(RateLimiter& limiter, const Workload& workload) {
        std::size_t allowed = 0, rejected = 0, unknown = 0;
        for (std::size_t i = 0; i < workload.size(); ++i) {
            const Request& r = workload[i];
            switch (limiter.check(workload.keyOf(r), r.time())) {
                case Decision::Allowed:       ++allowed;  break;
                case Decision::RateLimited:   ++rejected; break;
                case Decision::UnknownClient: ++unknown;  break;
            }
        }
        return SimResult(limiter.name(), allowed, rejected, unknown);
    }
};

}  // namespace rg