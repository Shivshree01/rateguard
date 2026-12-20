#pragma once
#include <memory>
#include <string>
#include <vector>
#include "client_manager.h"
#include "fixed_window.h"
#include "limiter.h"
#include "sliding_window_counter.h"
#include "sliding_window_log.h"
#include "token_bucket.h"

namespace rg {

// Creates a limiter from a short name, so the command line and benchmarks can pick algorithms by text.
class LimiterFactory {
public:
    static std::vector<std::string> names() { return {"fixed", "log", "counter", "bucket"}; }

    // Returns nullptr for an unknown name. The ClientManager must outlive the limiter.
    static std::unique_ptr<RateLimiter> create(const std::string& name, const ClientManager& cm) {
        if (name == "fixed")   return std::make_unique<FixedWindow>(cm);
        if (name == "log")     return std::make_unique<SlidingWindowLog>(cm);
        if (name == "counter") return std::make_unique<SlidingWindowCounter>(cm);
        if (name == "bucket")  return std::make_unique<TokenBucket>(cm);
        return nullptr;
    }
};

}  // namespace rg