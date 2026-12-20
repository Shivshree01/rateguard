#pragma once
#include <string>
#include "rateguard/client_manager.h"
#include "rateguard/clock.h"
#include "rateguard/limiter.h"

// Reusable test setup for any limiter: client "A" with limit 5 per 60s, plus a fake clock.
template <class Limiter>
class Fixture {
public:
    rg::ClientManager cm;
    rg::FakeClock clock;
    Limiter limiter;

    Fixture() : limiter(cm) { cm.registerClient("A", {5, 60000}); }

    rg::Decision hit(const std::string& id = "A") { return limiter.check(id, clock.now()); }

    // Send n requests at the current time; return how many were allowed.
    int burst(int n, const std::string& id = "A") {
        int allowed = 0;
        for (int i = 0; i < n; ++i) allowed += hit(id) == rg::Decision::Allowed;
        return allowed;
    }
};