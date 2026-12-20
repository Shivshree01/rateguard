#pragma once
#include <string>
#include "clock.h"

namespace rg {

enum class Decision { Allowed, RateLimited, UnknownClient };

// Common interface for every algorithm. Time is passed in, so limiters are pure
// and testable; the caller owns the Clock.
class RateLimiter {
public:
    virtual ~RateLimiter() = default;
    virtual Decision check(const std::string& apiKey, TimeMs now) = 0;
    virtual const char* name() const = 0;
};

}  // namespace rg