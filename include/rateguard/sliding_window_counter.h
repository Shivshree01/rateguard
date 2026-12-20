#pragma once
#include <algorithm>
#include <string>
#include <unordered_map>
#include "client_manager.h"
#include "limiter.h"

namespace rg {

// Sliding Window Counter: a cheap approximation of the Sliding Window Log.
// Keep two counters per client: the current fixed window and the previous one.
// Estimated requests in the last W ms =
//     previousCount * (fraction of the previous window still inside the sliding window) + currentCount
// O(1) time and O(1) memory per client, with far less boundary burst than Fixed Window.
// It is an ESTIMATE: it assumes the previous window's requests were spread evenly.
// Hardening: negative times are treated as 0; if time goes backwards the client stays in its newest window.
class SlidingWindowCounter : public RateLimiter {
    class State {
    public:
        explicit State(TimeMs start) : windowStart(start), current(0), previous(0) {}
        TimeMs windowStart;
        int current;
        int previous;
    };

    const ClientManager& clients_;
    std::unordered_map<std::string, State> state_;

public:
    explicit SlidingWindowCounter(const ClientManager& cm) : clients_(cm) {}

    Decision check(const std::string& apiKey, TimeMs now) override {
        const Config* cfg = clients_.find(apiKey);
        if (!cfg) return Decision::UnknownClient;
        now = sanitizeTime(now);

        const TimeMs w = cfg->windowMs();
        TimeMs start = (now / w) * w;
        auto& s = state_.try_emplace(apiKey, State(start)).first->second;

        if (start < s.windowStart) {  // time went backwards: stay in the newest window
            start = s.windowStart;
            now = std::max(now, start);
        }
        if (start != s.windowStart) {
            // Moved to the next window: current becomes previous. Skipped 2+ windows: previous is stale.
            s.previous = (start == s.windowStart + w) ? s.current : 0;
            s.current = 0;
            s.windowStart = start;
        }

        const double prevWeight = static_cast<double>(w - (now - start)) / w;
        const double estimate = s.previous * prevWeight + s.current;

        if (estimate >= cfg->limit()) return Decision::RateLimited;
        ++s.current;
        return Decision::Allowed;
    }

    const char* name() const override { return "SlidingWindowCounter"; }
};

}  // namespace rg