#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
#include "client_manager.h"
#include "rng.h"

namespace rg {

enum class Pattern { Steady, Burst, Boundary };

inline const char* patternName(Pattern p) {
    switch (p) {
        case Pattern::Steady:   return "steady";
        case Pattern::Burst:    return "burst";
        case Pattern::Boundary: return "boundary";
    }
    return "?";
}

inline bool parsePattern(const std::string& text, Pattern& out) {
    if (text == "steady")   { out = Pattern::Steady;   return true; }
    if (text == "burst")    { out = Pattern::Burst;    return true; }
    if (text == "boundary") { out = Pattern::Boundary; return true; }
    return false;
}

// All the knobs for one simulation. Setters return *this so calls can be chained:
//   WorkloadConfig().clients(10).requests(5000).pattern(Pattern::Burst)
class WorkloadConfig {
    int clients_ = 10;          // number of virtual clients
    int requests_ = 10000;      // total requests to generate
    int limit_ = 50;            // max requests per window, same for every client
    TimeMs windowMs_ = 60000;   // window length
    int windows_ = 10;          // how many windows of simulated time
    Pattern pattern_ = Pattern::Steady;
    uint64_t seed_ = 42;
    bool skewed_ = false;       // true: 20% of clients send 80% of the traffic

public:
    int clients() const { return clients_; }
    int requests() const { return requests_; }
    int limit() const { return limit_; }
    TimeMs windowMs() const { return windowMs_; }
    int windows() const { return windows_; }
    Pattern pattern() const { return pattern_; }
    uint64_t seed() const { return seed_; }
    bool skewed() const { return skewed_; }

    WorkloadConfig& clients(int v) { clients_ = v; return *this; }
    WorkloadConfig& requests(int v) { requests_ = v; return *this; }
    WorkloadConfig& limit(int v) { limit_ = v; return *this; }
    WorkloadConfig& windowMs(TimeMs v) { windowMs_ = v; return *this; }
    WorkloadConfig& windows(int v) { windows_ = v; return *this; }
    WorkloadConfig& pattern(Pattern v) { pattern_ = v; return *this; }
    WorkloadConfig& seed(uint64_t v) { seed_ = v; return *this; }
    WorkloadConfig& skewed(bool v) { skewed_ = v; return *this; }

    TimeMs durationMs() const { return windowMs_ * windows_; }

    bool valid() const {
        return clients_ > 0 && requests_ > 0 && limit_ > 0 && windowMs_ > 0 && windows_ >= 2 && windowMs_ <= INT64_MAX / windows_;
    }
};

// One simulated API call: when it arrives and which client sent it.
class Request {
    TimeMs time_;
    int client_;
public:
    Request(TimeMs time, int client) : time_(time), client_(client) {}
    TimeMs time() const { return time_; }
    int client() const { return client_; }  // index into the workload's client keys
};

// A complete, immutable list of requests sorted by time.
// Generated ONCE and replayed against every algorithm, so comparisons are fair.
class Workload {
    WorkloadConfig config_;
    std::vector<std::string> keys_;
    std::vector<Request> requests_;
public:
    Workload(const WorkloadConfig& cfg, std::vector<std::string> keys, std::vector<Request> reqs)
        : config_(cfg), keys_(std::move(keys)), requests_(std::move(reqs)) {}

    const WorkloadConfig& config() const { return config_; }
    std::size_t size() const { return requests_.size(); }
    const Request& operator[](std::size_t i) const { return requests_[i]; }
    int clientCount() const { return static_cast<int>(keys_.size()); }
    const std::string& keyOf(const Request& r) const { return keys_[static_cast<std::size_t>(r.client())]; }
    const std::string& key(int clientIndex) const { return keys_[static_cast<std::size_t>(clientIndex)]; }

    // Registers every virtual client with the workload's limit and window.
    void registerClients(ClientManager& cm) const {
        for (const std::string& k : keys_) cm.registerClient(k, Config(config_.limit(), config_.windowMs()));
    }
};

class WorkloadGenerator {
public:
    // Throws std::invalid_argument if the config is invalid.
    static Workload generate(const WorkloadConfig& cfg) {
        if (!cfg.valid())
            throw std::invalid_argument("invalid workload config (need clients, requests, limit, window > 0 and windows >= 2)");

        Rng rng(cfg.seed());
        const int n = cfg.requests();
        const TimeMs w = cfg.windowMs();

        std::vector<std::string> keys;
        for (int i = 0; i < cfg.clients(); ++i) keys.push_back("client-" + std::to_string(i));

        // Which client sends the next request?
        const int heavy = std::max(1, cfg.clients() / 5);
        auto pickClient = [&]() -> int {
            if (!cfg.skewed() || heavy >= cfg.clients()) return static_cast<int>(rng.uniform(static_cast<uint64_t>(cfg.clients())));
            if (rng.uniform01() < 0.8) return static_cast<int>(rng.uniform(static_cast<uint64_t>(heavy)));
            return heavy + static_cast<int>(rng.uniform(static_cast<uint64_t>(cfg.clients() - heavy)));
        };

        std::vector<Request> reqs;
        reqs.reserve(static_cast<std::size_t>(n));

        switch (cfg.pattern()) {
            case Pattern::Steady: {
                // Evenly spaced across the whole simulated duration.
                const TimeMs duration = cfg.durationMs();
                for (int i = 0; i < n; ++i) {
                    const TimeMs q = duration / n, r = duration % n;  // exact floor(i*duration/n) without overflow
                    const TimeMs t = static_cast<TimeMs>(i) * q + static_cast<TimeMs>(i) * r / n;
                    reqs.emplace_back(t, pickClient());
                }
                break;
            }
            case Pattern::Burst: {
                // One short, intense burst per window, at a random spot inside that window.
                const TimeMs span = std::max<TimeMs>(1, w / 100);  // each burst lasts ~1% of a window
                std::vector<TimeMs> burstStart;
                for (int s = 0; s < cfg.windows(); ++s)
                    burstStart.push_back(static_cast<TimeMs>(s) * w + static_cast<TimeMs>(rng.uniform(static_cast<uint64_t>(w - span + 1))));
                for (int i = 0; i < n; ++i) {
                    TimeMs t = burstStart[static_cast<std::size_t>(i % cfg.windows())] + static_cast<TimeMs>(rng.uniform(static_cast<uint64_t>(span)));
                    reqs.emplace_back(t, pickClient());
                }
                break;
            }
            case Pattern::Boundary: {
                // Bursts straddle window edges: half just BEFORE an edge, half just AFTER it.
                // Only odd edges (1W, 3W, 5W, ...) are used, so each burst has a quiet window on both
                // sides. That is what exposes Fixed Window: it sees two separate windows and allows
                // the limit twice, while a rolling window sees one burst.
                const TimeMs spread = std::max<TimeMs>(1, std::min<TimeMs>(50, w / 2));
                const int edges = cfg.windows() / 2;
                for (int i = 0; i < n; ++i) {
                    const TimeMs edge = static_cast<TimeMs>(2 * (i % edges) + 1) * w;
                    const bool after = ((i / edges) % 2) == 1;
                    const TimeMs offset = static_cast<TimeMs>(rng.uniform(static_cast<uint64_t>(spread)));
                    reqs.emplace_back(after ? edge + offset : edge - 1 - offset, pickClient());
                }
                break;
            }
        }

        // Replay order is time order. stable_sort keeps ties in generation order (deterministic).
        std::stable_sort(reqs.begin(), reqs.end(),
                         [](const Request& a, const Request& b) { return a.time() < b.time(); });
        return Workload(cfg, std::move(keys), std::move(reqs));
    }
};

}  // namespace rg