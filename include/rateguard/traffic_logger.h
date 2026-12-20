#pragma once
#include <cstddef>
#include <string>
#include <unordered_map>
#include "circular_buffer.h"
#include "limiter.h"

namespace rg {

// Allowed / rejected counts for one client.
class ClientStats {
    std::size_t allowed_ = 0;
    std::size_t rejected_ = 0;
public:
    void add(Decision d) {
        if (d == Decision::Allowed) ++allowed_;
        else if (d == Decision::RateLimited) ++rejected_;
    }
    std::size_t allowed() const { return allowed_; }
    std::size_t rejected() const { return rejected_; }
    std::size_t total() const { return allowed_ + rejected_; }
};

// One recorded decision.
class LogEntry {
    TimeMs time_;
    std::string apiKey_;
    Decision decision_;
public:
    LogEntry(TimeMs time, std::string apiKey, Decision decision)
        : time_(time), apiKey_(std::move(apiKey)), decision_(decision) {}
    TimeMs time() const { return time_; }
    const std::string& apiKey() const { return apiKey_; }
    Decision decision() const { return decision_; }
};

// Records every decision: running totals, per-client stats, and a bounded recent history.
// Unknown API keys are counted in the totals only (never get a per-client entry), and the key
// stored in the recent history is cut to kMaxLoggedKeyLength characters, so garbage keys from
// outside cannot make the logger's memory grow (history size is capacity x a small fixed bound).
class TrafficLogger {
    std::unordered_map<std::string, ClientStats> perClient_;
    CircularBuffer<LogEntry> recent_;
    std::size_t allowed_ = 0;
    std::size_t rejected_ = 0;
    std::size_t unknown_ = 0;

public:
    static constexpr std::size_t kMaxLoggedKeyLength = 64;

    explicit TrafficLogger(std::size_t recentCapacity = 1000) : recent_(recentCapacity) {}

    void record(const std::string& apiKey, TimeMs time, Decision decision) {
        switch (decision) {
            case Decision::Allowed:       ++allowed_;  break;
            case Decision::RateLimited:   ++rejected_; break;
            case Decision::UnknownClient: ++unknown_;  break;
        }
        if (decision != Decision::UnknownClient) perClient_[apiKey].add(decision);
        recent_.push(LogEntry(time, apiKey.substr(0, kMaxLoggedKeyLength), decision));
    }

    std::size_t allowed() const { return allowed_; }
    std::size_t rejected() const { return rejected_; }
    std::size_t unknown() const { return unknown_; }
    std::size_t total() const { return allowed_ + rejected_ + unknown_; }

    // nullptr if this client never made a known request.
    const ClientStats* statsFor(const std::string& apiKey) const {
        auto it = perClient_.find(apiKey);
        return it == perClient_.end() ? nullptr : &it->second;
    }

    const CircularBuffer<LogEntry>& recent() const { return recent_; }
};

}  // namespace rg