#include <climits>
#include <cstdint>
#include <string>
#include "mini_test.h"
#include "fixture.h"
#include "rateguard/fixed_window.h"
#include "rateguard/sliding_window_counter.h"
#include "rateguard/sliding_window_log.h"
#include "rateguard/token_bucket.h"
#include "rateguard/workload.h"

using namespace rg;

// Each edge case is written once as a template and run against all four algorithms.
#define FOR_ALL_LIMITERS(fn) \
    fn<FixedWindow>();       \
    fn<SlidingWindowLog>();  \
    fn<SlidingWindowCounter>(); \
    fn<TokenBucket>();

template <class L> static void firstRequestAndUnknownClients() {
    Fixture<L> f;
    CHECK(f.hit() == Decision::Allowed);                       // empty history: first request is fine
    for (int i = 0; i < 1000; ++i) CHECK(f.hit("ghost") == Decision::UnknownClient);
    CHECK(f.burst(4) == 4);                                    // ghosts did not disturb client A
    CHECK(f.hit() == Decision::RateLimited);
}
TEST_CASE("Edge: empty history, and unknown clients leave no trace") { FOR_ALL_LIMITERS(firstRequestAndUnknownClients) }

template <class L> static void limitOfOne() {
    ClientManager cm;
    cm.registerClient("one", {1, 1000});
    L limiter(cm);
    CHECK(limiter.check("one", 0) == Decision::Allowed);
    CHECK(limiter.check("one", 0) == Decision::RateLimited);
    CHECK(limiter.check("one", 999) == Decision::RateLimited);
    CHECK(limiter.check("one", 2000) == Decision::Allowed);
}
TEST_CASE("Edge: limit of one request") { FOR_ALL_LIMITERS(limitOfOne) }

template <class L> static void windowOfOneMillisecond() {
    ClientManager cm;
    cm.registerClient("tiny", {3, 1});
    L limiter(cm);
    int allowed = 0;
    for (int i = 0; i < 6; ++i) allowed += limiter.check("tiny", 5) == Decision::Allowed;
    CHECK(allowed == 3);
    allowed = 0;
    for (int i = 0; i < 6; ++i) allowed += limiter.check("tiny", 1000) == Decision::Allowed;
    CHECK(allowed == 3);
}
TEST_CASE("Edge: one-millisecond window") { FOR_ALL_LIMITERS(windowOfOneMillisecond) }

template <class L> static void hugeLimit() {
    ClientManager cm;
    cm.registerClient("big", {INT_MAX, 60000});
    L limiter(cm);
    int allowed = 0;
    for (int i = 0; i < 100000; ++i) allowed += limiter.check("big", i) == Decision::Allowed;
    CHECK(allowed == 100000);
}
TEST_CASE("Edge: limit of INT_MAX never rejects") { FOR_ALL_LIMITERS(hugeLimit) }

template <class L> static void hugeWindow() {
    ClientManager cm;
    cm.registerClient("long", {5, INT64_MAX / 4});
    L limiter(cm);
    int allowed = 0;
    for (int i = 0; i < 10; ++i) allowed += limiter.check("long", 0) == Decision::Allowed;
    CHECK(allowed == 5);
    CHECK(limiter.check("long", 1000000000000LL) == Decision::RateLimited);   // no overflow, still limited
}
TEST_CASE("Edge: enormous window does not overflow") { FOR_ALL_LIMITERS(hugeWindow) }

template <class L> static void manyClients() {
    ClientManager cm;
    for (int i = 0; i < 10000; ++i) cm.registerClient("c" + std::to_string(i), {2, 60000});
    L limiter(cm);
    int allowed = 0, rejected = 0;
    for (int i = 0; i < 10000; ++i)
        for (int k = 0; k < 3; ++k) {
            Decision d = limiter.check("c" + std::to_string(i), 100);
            allowed += d == Decision::Allowed;
            rejected += d == Decision::RateLimited;
        }
    CHECK(allowed == 20000);
    CHECK(rejected == 10000);
}
TEST_CASE("Edge: 10,000 clients keep independent limits") { FOR_ALL_LIMITERS(manyClients) }

template <class L> static void longKey() {
    ClientManager cm;
    const std::string key(10000, 'k');
    CHECK(cm.registerClient(key, {2, 1000}));
    L limiter(cm);
    CHECK(limiter.check(key, 0) == Decision::Allowed);
    CHECK(limiter.check(key, 0) == Decision::Allowed);
    CHECK(limiter.check(key, 0) == Decision::RateLimited);
}
TEST_CASE("Edge: very long API key") { FOR_ALL_LIMITERS(longKey) }

template <class L> static void identicalTimestamps() {
    Fixture<L> f;
    f.clock.set(500);
    CHECK(f.burst(10) == 5);
}
TEST_CASE("Edge: identical timestamps count individually (all algorithms)") { FOR_ALL_LIMITERS(identicalTimestamps) }

template <class L> static void negativeTime() {
    Fixture<L> f;
    f.clock.set(-70000);
    CHECK(f.burst(6) == 5);       // treated as t = 0, no crash, limit still enforced
    f.clock.set(10);
    CHECK(f.burst(5) == 0);       // t = -70000 really was t = 0, so 10 ms later nothing has recovered
}
TEST_CASE("Edge: negative timestamps are treated as zero") { FOR_ALL_LIMITERS(negativeTime) }

template <class L> static void backwardsTimeNoExtraCapacity() {
    Fixture<L> f;
    f.clock.set(70000);
    CHECK(f.burst(5) == 5);
    f.clock.set(10000);           // clock jumps back into an older window
    CHECK(f.burst(5) == 0);       // must NOT reset the counter / refill the bucket
}
TEST_CASE("Edge: time going backwards never creates extra capacity") { FOR_ALL_LIMITERS(backwardsTimeNoExtraCapacity) }

template <class L> static void backwardsTimeDoesNotDoubleCredit() {
    Fixture<L> f;
    f.clock.set(100000);
    CHECK(f.burst(5) == 5);
    f.clock.set(0);
    CHECK(f.burst(5) == 0);
    f.clock.set(111999);          // only 11.999 s after the real drain: still short of one token
    CHECK(f.hit() == Decision::RateLimited);
}
TEST_CASE("Edge: an old timestamp cannot make elapsed time count twice") { FOR_ALL_LIMITERS(backwardsTimeDoesNotDoubleCredit) }

TEST_CASE("Edge: token bucket gets a token exactly 12 s after a backwards blip") {
    Fixture<TokenBucket> f;
    f.clock.set(100000);
    f.burst(5);
    f.clock.set(0);
    f.hit();
    f.clock.set(112000);
    CHECK(f.hit() == Decision::Allowed);
}

TEST_CASE("Edge: sliding log handles an out-of-order (late) timestamp") {
    ClientManager cm;
    cm.registerClient("A", {2, 100});
    SlidingWindowLog log(cm);
    CHECK(log.check("A", 200) == Decision::Allowed);
    CHECK(log.check("A", 100) == Decision::Allowed);     // arrives late; treated as t=200
    CHECK(log.check("A", 250) == Decision::RateLimited); // both entries are at 200, still inside the window
    CHECK(log.check("A", 300) == Decision::Allowed);     // 200 <= 300-100: both expired together
    CHECK(log.storedTimestamps() == 1);
}

TEST_CASE("Edge: duplicate registration keeps the original config") {
    ClientManager cm;
    CHECK(cm.registerClient("A", {5, 1000}));
    CHECK(!cm.registerClient("A", {9, 2000}));
    CHECK(cm.find("A")->limit() == 5);
    CHECK(cm.find("A")->windowMs() == 1000);
    CHECK(cm.registerClient("B", {1, 1}));                // smallest legal config
}

TEST_CASE("Edge: workload with an enormous window does not overflow") {
    WorkloadConfig huge = WorkloadConfig().clients(2).requests(1000).windowMs(INT64_MAX / 20).windows(10).pattern(Pattern::Steady);
    Workload w = WorkloadGenerator::generate(huge);
    bool ok = w.size() == 1000;
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (w[i].time() < 0 || w[i].time() >= huge.durationMs()) ok = false;
        if (i > 0 && w[i].time() < w[i - 1].time()) ok = false;
    }
    CHECK(ok);
    bool threw = false;                                   // window * windows would overflow: refused
    try { WorkloadGenerator::generate(WorkloadConfig().windowMs(INT64_MAX / 2).windows(10)); }
    catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
}

TEST_CASE("Edge: one million requests through each algorithm stays correct") {
    for (int algo = 0; algo < 4; ++algo) {
        ClientManager cm;
        cm.registerClient("A", {1000, 1000});            // 1000 per second
        FixedWindow fw(cm); SlidingWindowLog lg(cm); SlidingWindowCounter sc(cm); TokenBucket tb(cm);
        RateLimiter* limiter = algo == 0 ? static_cast<RateLimiter*>(&fw) : algo == 1 ? static_cast<RateLimiter*>(&lg)
                              : algo == 2 ? static_cast<RateLimiter*>(&sc) : static_cast<RateLimiter*>(&tb);
        long long allowed = 0;
        for (int i = 0; i < 1000000; ++i) allowed += limiter->check("A", i / 10) == Decision::Allowed;  // 10,000 req/s for 100 s
        // 100 seconds at 1000/s is about 100,000 allowed (plus the token bucket's initial burst)
        CHECK(allowed >= 99000);
        CHECK(allowed <= 101500);
    }
}