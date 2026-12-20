#pragma once
#include <cstddef>
#include <deque>
#include <string>
#include <unordered_map>
#include "client_manager.h"
#include "limiter.h"

namespace rg {

// Sliding Window Log: remember the timestamp of every ALLOWED request.
// On each request, drop timestamps that have left the window, then count what's left.
//
// Window rule: a request at time t counts against requests in the interval (now - W, now].
// A timestamp exactly W ms old has EXPIRED (we use <=, not <).
//
// Exact (no boundary burst). Cost: O(1) amortized time, O(limit) memory per client.
// Hardening: negative times are treated as 0; a timestamp older than the newest logged one is
// raised to it, which keeps the deque sorted so expiry from the front stays correct.
class SlidingWindowLog : public RateLimiter {
    const ClientManager& clients_;
    std::unordered_map<std::string, std::deque<TimeMs>> log_;

public:
    explicit SlidingWindowLog(const ClientManager& cm) : clients_(cm) {}

    Decision check(const std::string& apiKey, TimeMs now) override {
        const Config* cfg = clients_.find(apiKey);
        if (!cfg) return Decision::UnknownClient;
        now = sanitizeTime(now);

        std::deque<TimeMs>& q = log_[apiKey];
        if (!q.empty() && now < q.back()) now = q.back();  // time went backwards
        const TimeMs cutoff = now - cfg->windowMs();
        while (!q.empty() && q.front() <= cutoff) q.pop_front();

        if (static_cast<int>(q.size()) >= cfg->limit()) return Decision::RateLimited;
        q.push_back(now);  // only allowed requests are logged
        return Decision::Allowed;
    }

    // For the memory comparison: how many timestamps are currently stored.
    std::size_t storedTimestamps() const {
        std::size_t total = 0;
        for (const auto& entry : log_) total += entry.second.size();
        return total;
    }

    const char* name() const override { return "SlidingWindowLog"; }
};

}  // namespace rg