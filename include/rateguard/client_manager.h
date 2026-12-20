#pragma once
#include <cstddef>
#include <string>
#include <unordered_map>
#include "clock.h"

namespace rg {

// One client's rate-limit rule: "limit requests per windowMs milliseconds".
class Config {
    int limit_;
    TimeMs windowMs_;
public:
    Config(int limit, TimeMs windowMs) : limit_(limit), windowMs_(windowMs) {}
    int limit() const { return limit_; }
    TimeMs windowMs() const { return windowMs_; }
    bool valid() const { return limit_ > 0 && windowMs_ > 0; }
};

// Registers API clients and stores each one's rate-limit config.
// Backed by std::unordered_map for now; a custom hash table can replace it later.
class ClientManager {
    std::unordered_map<std::string, Config> clients_;
public:
    // Returns false if the id is empty, already registered, or the config is invalid.
    bool registerClient(const std::string& apiKey, const Config& cfg) {
        if (apiKey.empty() || !cfg.valid()) return false;
        return clients_.emplace(apiKey, cfg).second;
    }
    // nullptr if unknown.
    const Config* find(const std::string& apiKey) const {
        auto it = clients_.find(apiKey);
        return it == clients_.end() ? nullptr : &it->second;
    }
    std::size_t size() const { return clients_.size(); }
};

}  // namespace rg