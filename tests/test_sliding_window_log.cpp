#include "mini_test.h"
#include "fixture.h"
#include "rateguard/sliding_window_log.h"

using namespace rg;
using F = Fixture<SlidingWindowLog>;

TEST_CASE("SlidingWindowLog: first N allowed, N+1 rejected") {
    F f;
    for (int i = 0; i < 5; ++i) CHECK(f.hit() == Decision::Allowed);
    CHECK(f.hit() == Decision::RateLimited);
}

TEST_CASE("SlidingWindowLog: a timestamp expires exactly W ms after it was made") {
    F f;
    f.burst(5);                                  // five requests at t=0
    f.clock.set(59999);
    CHECK(f.hit() == Decision::RateLimited);     // age 59999 -> still counts
    f.clock.set(60000);
    CHECK(f.hit() == Decision::Allowed);         // age 60000 -> expired (<= rule)
}

TEST_CASE("SlidingWindowLog: boundary burst is blocked") {
    F f;
    f.clock.set(59999);
    int allowed = f.burst(5);
    f.clock.set(60000);
    allowed += f.burst(5);                       // fixed window would allow all 5 here
    CHECK(allowed == 5);
    f.clock.set(119998);
    CHECK(f.hit() == Decision::RateLimited);
    f.clock.set(119999);
    CHECK(f.hit() == Decision::Allowed);         // the t=59999 requests have just expired
}

TEST_CASE("SlidingWindowLog: rejected requests are not logged") {
    F f;
    f.cm.registerClient("B", {2, 60000});
    f.burst(2, "B");                             // t=0, two allowed
    f.clock.set(30000);
    CHECK(f.burst(50, "B") == 0);                // hammering must not extend the block
    f.clock.set(60000);
    CHECK(f.burst(2, "B") == 2);                 // t=0 entries expired; rejects left no trace
}

TEST_CASE("SlidingWindowLog: clients independent, unknown reported") {
    F f;
    f.cm.registerClient("B", {2, 60000});
    f.burst(5, "A");
    CHECK(f.hit("A") == Decision::RateLimited);
    CHECK(f.hit("B") == Decision::Allowed);
    CHECK(f.hit("nobody") == Decision::UnknownClient);
}

TEST_CASE("SlidingWindowLog: identical timestamps count individually") {
    F f;
    f.clock.set(777);
    CHECK(f.burst(10) == 5);
}

TEST_CASE("SlidingWindowLog: memory stays bounded by the limit") {
    F f;
    for (int t = 0; t < 1000; ++t) { f.clock.set(t * 10); f.hit(); }
    CHECK(f.limiter.storedTimestamps() <= 5);
}