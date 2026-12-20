#include "mini_test.h"
#include "fixture.h"
#include "rateguard/sliding_window_counter.h"

using namespace rg;
using F = Fixture<SlidingWindowCounter>;

TEST_CASE("SlidingWindowCounter: first N allowed, N+1 rejected") {
    F f;
    CHECK(f.burst(5) == 5);
    CHECK(f.hit() == Decision::RateLimited);
}

TEST_CASE("SlidingWindowCounter: boundary burst is blocked") {
    F f;
    f.clock.set(59999);
    f.burst(5);
    f.clock.set(60000);                          // previous window still counts at full weight
    CHECK(f.burst(5) == 0);
}

TEST_CASE("SlidingWindowCounter: previous window fades out linearly") {
    F f;
    f.clock.set(59999);
    f.burst(5);
    f.clock.set(90000);                          // halfway: estimate = 5*0.5 + current
    CHECK(f.burst(10) == 3);                     // 2.5, 3.5, 4.5 allowed; 5.5 rejected
}

TEST_CASE("SlidingWindowCounter: history older than one full window is ignored") {
    F f;
    f.burst(5);                                  // window 0
    f.clock.set(180000);                         // window 3 -> window 2 was empty
    CHECK(f.burst(5) == 5);
}

TEST_CASE("SlidingWindowCounter: clients independent, unknown reported") {
    F f;
    f.cm.registerClient("B", {2, 60000});
    f.burst(5, "A");
    CHECK(f.hit("A") == Decision::RateLimited);
    CHECK(f.burst(5, "B") == 2);
    CHECK(f.hit("nobody") == Decision::UnknownClient);
}