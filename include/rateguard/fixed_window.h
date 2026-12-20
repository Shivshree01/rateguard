#pragma once
#include <string>
#include <unordered_map>
#include "client_manager.h"
#include "limiter.h"

namespace rg {

// Fixed Window Counter: time is cut into aligned windows [k*W, (k+1)*W).
// Each client has one counter that resets when a new window starts.
// O(1) time and O(1) memory per client. Weakness: boundary bursts (up to 2x limit).
// Hardening: negative times are treated as 0; if time goes backwards the client stays in its
// newest window, so a jittery clock can never reset the counter and create extra capacity.
class FixedWindow : public RateLimiter {
    // Per-client bookkeeping: which window we're in and how many requests it has seen.
    class State {
    public:
        State(TimeMs start, int count) : windowStart(start), count(count) {}
        TimeMs windowStart;
        int count;
    };

    const ClientManager& clients_;
    std::unordered_map<std::string, State> state_;

public:
    explicit FixedWindow(const ClientManager& cm) : clients_(cm) {}

    Decision check(const std::string& apiKey, TimeMs now) override {
        const Config* cfg = clients_.find(apiKey);
        if (!cfg) return Decision::UnknownClient;
        now = sanitizeTime(now);

        TimeMs start = (now / cfg->windowMs()) * cfg->windowMs();
        auto& s = state_.try_emplace(apiKey, State(start, 0)).first->second;
        if (start < s.windowStart) start = s.windowStart;  // time went backwards: stay in newest window
        if (s.windowStart != start) { s.windowStart = start; s.count = 0; }

        if (s.count >= cfg->limit()) return Decision::RateLimited;
        ++s.count;
        return Decision::Allowed;
    }
    const char* name() const override { return "FixedWindow"; }
};

}  // namespace rg