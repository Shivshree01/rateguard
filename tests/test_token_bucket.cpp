#include "mini_test.h"
#include "fixture.h"
#include "rateguard/token_bucket.h"

using namespace rg;
using F = Fixture<TokenBucket>;   // client A: capacity 5, refills 5 tokens / 60s = 1 token per 12s

TEST_CASE("TokenBucket: bucket starts full, then empties") {
    F f;
    CHECK(f.burst(5) == 5);
    CHECK(f.hit() == Decision::RateLimited);
}

TEST_CASE("TokenBucket: one token returns after exactly 12s") {
    F f;
    f.burst(5);
    f.clock.set(11999);
    CHECK(f.hit() == Decision::RateLimited);
    f.clock.set(12000);
    CHECK(f.hit() == Decision::Allowed);
    CHECK(f.hit() == Decision::RateLimited);     // only one token had refilled
}

TEST_CASE("TokenBucket: fractional tokens accumulate across rejected requests") {
    F f;
    f.burst(5);
    f.clock.set(6000);
    CHECK(f.hit() == Decision::RateLimited);     // 0.5 token
    f.clock.set(12000);
    CHECK(f.hit() == Decision::Allowed);         // 0.5 + 0.5 = 1 token
}

TEST_CASE("TokenBucket: idle time never banks more than the capacity") {
    F f;
    f.burst(5);
    f.clock.set(10 * 60 * 1000);                 // ten idle minutes
    CHECK(f.burst(20) == 5);
}

TEST_CASE("TokenBucket: rejected requests do not consume tokens") {
    F f;
    f.burst(5);
    f.clock.set(6000);
    for (int i = 0; i < 100; ++i) f.hit();       // all rejected
    f.clock.set(12000);
    CHECK(f.hit() == Decision::Allowed);
}

TEST_CASE("TokenBucket: long-run average equals limit/window") {
    F f;
    int allowed = 0;
    for (int t = 0; t <= 120000; t += 1000) { f.clock.set(t); allowed += f.hit() == Decision::Allowed; }
    CHECK(allowed == 15);                        // 5 starting tokens + 10 refilled in 120s
}

TEST_CASE("TokenBucket: clients independent, unknown reported") {
    F f;
    f.cm.registerClient("B", {2, 60000});
    f.burst(5, "A");
    CHECK(f.hit("A") == Decision::RateLimited);
    CHECK(f.burst(5, "B") == 2);
    CHECK(f.hit("nobody") == Decision::UnknownClient);
}