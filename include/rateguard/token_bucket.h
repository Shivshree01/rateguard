#pragma once
#include <algorithm>
#include <string>
#include <unordered_map>
#include "client_manager.h"
#include "limiter.h"

namespace rg {

// Token Bucket: each client has a bucket holding up to `limit` tokens (capacity).
// Tokens refill continuously at `limit` tokens per `windowMs` (the average rate).
// A request costs 1 token. Allows a burst of up to `limit`, then the sustained average rate.
//
// Decisions: the bucket starts FULL; tokens are fractional (double); refill is computed
// lazily from elapsed time at each request (no background timer needed).
// O(1) time, O(1) memory per client.
// Hardening: negative times are treated as 0; lastRefill never moves backwards, so a request
// with an old timestamp cannot cause the same elapsed time to be credited twice.
class TokenBucket : public RateLimiter {
    class State {
    public:
        State(double t, TimeMs last) : tokens(t), lastRefill(last) {}
        double tokens;
        TimeMs lastRefill;
    };

    static constexpr double kEpsilon = 1e-9;  // guards against floating-point dust

    const ClientManager& clients_;
    std::unordered_map<std::string, State> state_;

public:
    explicit TokenBucket(const ClientManager& cm) : clients_(cm) {}

    Decision check(const std::string& apiKey, TimeMs now) override {
        const Config* cfg = clients_.find(apiKey);
        if (!cfg) return Decision::UnknownClient;
        now = sanitizeTime(now);

        const double capacity = cfg->limit();
        auto& s = state_.try_emplace(apiKey, State(capacity, now)).first->second;

        const TimeMs elapsed = std::max<TimeMs>(0, now - s.lastRefill);
        s.tokens = std::min(capacity, s.tokens + static_cast<double>(elapsed) * cfg->limit() / cfg->windowMs());
        s.lastRefill = std::max(s.lastRefill, now);  // never move backwards

        if (s.tokens < 1.0 - kEpsilon) return Decision::RateLimited;
        s.tokens -= 1.0;
        return Decision::Allowed;
    }

    const char* name() const override { return "TokenBucket"; }
};

}  // namespace rg