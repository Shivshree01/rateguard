#include <iostream>
#include <memory>
#include <vector>
#include "rateguard/fixed_window.h"
#include "rateguard/sliding_window_counter.h"
#include "rateguard/sliding_window_log.h"
#include "rateguard/token_bucket.h"

// Same traffic for each algorithm: 5 requests at t=59999ms and 5 more at t=60000ms.
// Rule: 5 requests per 60 seconds.
int main() {
    using namespace rg;
    ClientManager cm;
    cm.registerClient("DemoStore", {5, 60000});

    std::vector<std::unique_ptr<RateLimiter>> limiters;
    limiters.push_back(std::make_unique<FixedWindow>(cm));
    limiters.push_back(std::make_unique<SlidingWindowLog>(cm));
    limiters.push_back(std::make_unique<SlidingWindowCounter>(cm));
    limiters.push_back(std::make_unique<TokenBucket>(cm));

    std::cout << "Boundary-burst demo: limit = 5 requests / 60s\n"
              << "Traffic: 5 requests at t=59999ms, then 5 more at t=60000ms (1 ms later)\n\n";
    for (auto& limiter : limiters) {
        int allowed = 0;
        for (TimeMs t : {59999, 60000})
            for (int i = 0; i < 5; ++i)
                allowed += limiter->check("DemoStore", t) == Decision::Allowed;
        std::cout << limiter->name() << ": allowed " << allowed << " of 10\n";
    }
}