#include "mini_test.h"
#include "fixture.h"
#include "rateguard/fixed_window.h"

using namespace rg;
using F = Fixture<FixedWindow>;

TEST_CASE("FixedWindow: first N allowed, N+1 rejected") {
    F f;
    for (int i = 0; i < 5; ++i) CHECK(f.hit() == Decision::Allowed);
    CHECK(f.hit() == Decision::RateLimited);
}

TEST_CASE("FixedWindow: counter resets exactly when the next window begins") {
    F f;
    f.burst(5);
    CHECK(f.hit() == Decision::RateLimited);
    f.clock.set(59999);
    CHECK(f.hit() == Decision::RateLimited);
    f.clock.set(60000);
    CHECK(f.hit() == Decision::Allowed);
}

TEST_CASE("FixedWindow: clients have independent limits") {
    F f;
    f.cm.registerClient("B", {2, 60000});
    f.burst(5, "A");
    CHECK(f.hit("A") == Decision::RateLimited);
    CHECK(f.hit("B") == Decision::Allowed);
    CHECK(f.hit("B") == Decision::Allowed);
    CHECK(f.hit("B") == Decision::RateLimited);
}

TEST_CASE("FixedWindow: unknown client is reported") {
    F f;
    CHECK(f.hit("nobody") == Decision::UnknownClient);
}

TEST_CASE("invalid configs are refused at registration") {
    ClientManager cm;
    CHECK(!cm.registerClient("X", {0, 60000}));
    CHECK(!cm.registerClient("X", {-1, 60000}));
    CHECK(!cm.registerClient("X", {5, 0}));
    CHECK(!cm.registerClient("", {5, 60000}));
    CHECK(cm.registerClient("X", {5, 60000}));
    CHECK(!cm.registerClient("X", {9, 1000}));  // duplicate
    CHECK(cm.size() == 1);
}

TEST_CASE("FixedWindow: identical timestamps count individually") {
    F f;
    f.clock.set(1234);
    CHECK(f.burst(10) == 5);
}

TEST_CASE("FixedWindow: boundary burst lets 2x the limit through (known weakness)") {
    F f;
    f.clock.set(59999);
    int allowed = f.burst(5);
    f.clock.set(60000);
    allowed += f.burst(5);
    CHECK(allowed == 10);
}