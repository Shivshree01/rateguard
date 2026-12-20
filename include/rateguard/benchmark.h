#pragma once
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include "alloc_tracker.h"
#include "limiter_factory.h"
#include "simulator.h"
#include "sorting.h"
#include "workload.h"

namespace rg {

// Measurements for one algorithm on one workload.
class BenchResult {
    std::string algorithm_;
    std::string pattern_;
    std::size_t requests_;
    std::size_t allowed_;
    std::size_t rejected_;
    double medianNs_;        // median time to process the WHOLE workload, in nanoseconds
    long long peakBytes_;    // peak heap bytes used by the algorithm's state
public:
    BenchResult(std::string algorithm, std::string pattern, std::size_t requests, std::size_t allowed,
                std::size_t rejected, double medianNs, long long peakBytes)
        : algorithm_(std::move(algorithm)), pattern_(std::move(pattern)), requests_(requests),
          allowed_(allowed), rejected_(rejected), medianNs_(medianNs), peakBytes_(peakBytes) {}

    const std::string& algorithm() const { return algorithm_; }
    const std::string& pattern() const { return pattern_; }
    std::size_t requests() const { return requests_; }
    std::size_t allowed() const { return allowed_; }
    std::size_t rejected() const { return rejected_; }
    double medianNs() const { return medianNs_; }
    long long peakBytes() const { return peakBytes_; }

    double totalMs() const { return medianNs_ / 1e6; }
    double latencyNs() const { return requests_ ? medianNs_ / static_cast<double>(requests_) : 0.0; }
    double throughput() const { return medianNs_ > 0 ? static_cast<double>(requests_) * 1e9 / medianNs_ : 0.0; }
    double allowedPercent() const { return requests_ ? 100.0 * static_cast<double>(allowed_) / static_cast<double>(requests_) : 0.0; }
    double peakKb() const { return static_cast<double>(peakBytes_) / 1024.0; }
};

// Written after every timed run so the compiler cannot optimise the work away.
inline volatile std::size_t& benchSink() { static volatile std::size_t sink = 0; return sink; }

class Benchmark {
public:
    // Replays `workload` through the named algorithm.
    //  - warmups: untimed runs to warm caches before measuring
    //  - repeats: timed samples; the MEDIAN is reported (robust against a noisy outlier)
    // Each timed run builds a fresh limiter, so the time includes creating per-client state.
    // Tiny workloads are run many times per sample so the clock can measure them.
    // Memory comes from a separate untimed run (needs alloc_hooks.h linked in; otherwise it reads 0).
    static BenchResult run(const std::string& algo, const Workload& workload, int repeats = 5, int warmups = 1) {
        ClientManager cm;
        workload.registerClients(cm);
        if (!LimiterFactory::create(algo, cm)) throw std::invalid_argument("unknown algorithm '" + algo + "'");

        // 1) correctness + memory pass
        AllocTracker::reset();
        std::size_t allowed = 0, rejected = 0;
        std::string fullName;
        long long peak = 0;
        {
            std::unique_ptr<RateLimiter> limiter = LimiterFactory::create(algo, cm);
            const SimResult r = Simulator::run(*limiter, workload);
            peak = AllocTracker::peakBytes();
            allowed = r.allowed();
            rejected = r.rejected();
            fullName = r.algorithm();
        }

        // 2) timing passes
        const std::size_t n = workload.size();
        const int inner = static_cast<int>(std::max<std::size_t>(1, std::min<std::size_t>(1000, 200000 / std::max<std::size_t>(1, n))));
        auto oneRun = [&]() {
            std::unique_ptr<RateLimiter> limiter = LimiterFactory::create(algo, cm);
            benchSink() = Simulator::run(*limiter, workload).allowed();
        };
        for (int i = 0; i < warmups; ++i) oneRun();

        std::vector<double> samples;
        for (int rep = 0; rep < std::max(1, repeats); ++rep) {
            const auto t0 = std::chrono::steady_clock::now();
            for (int k = 0; k < inner; ++k) oneRun();
            const auto t1 = std::chrono::steady_clock::now();
            const double ns = static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
            samples.push_back(ns / inner);
        }
        return BenchResult(fullName, patternName(workload.config().pattern()), n, allowed, rejected, median(samples), peak);
    }
};

}  // namespace rg