#pragma once
#include <string>
#include "clock.h"
#include "limiter.h"
#include "traffic_logger.h"

namespace rg {

// The result of handling one request. httpStatus() is what an HTTP layer would return.
class Response {
    Decision decision_;
public:
    explicit Response(Decision d) : decision_(d) {}
    Decision decision() const { return decision_; }
    bool allowed() const { return decision_ == Decision::Allowed; }
    int httpStatus() const {
        switch (decision_) {
            case Decision::Allowed:       return 200;
            case Decision::RateLimited:   return 429;  // Too Many Requests
            case Decision::UnknownClient: return 401;  // Unauthorized
        }
        return 500;
    }
};

// Ties the pieces together: reads the clock, asks the chosen algorithm, logs the outcome.
// An HTTP server would call handle() once per incoming request.
class RequestProcessor {
    RateLimiter& limiter_;
    const Clock& clock_;
    TrafficLogger& logger_;
public:
    RequestProcessor(RateLimiter& limiter, const Clock& clock, TrafficLogger& logger)
        : limiter_(limiter), clock_(clock), logger_(logger) {}

    Response handle(const std::string& apiKey) {
        const TimeMs now = clock_.now();
        const Decision d = limiter_.check(apiKey, now);
        logger_.record(apiKey, now, d);
        return Response(d);
    }
};

}  // namespace rg