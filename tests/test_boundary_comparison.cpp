#include "mini_test.h"
#include "fixture.h"
#include "rateguard/fixed_window.h"
#include "rateguard/sliding_window_counter.h"
#include "rateguard/sliding_window_log.h"
#include "rateguard/token_bucket.h"

using namespace rg;

// Same traffic for every algorithm: 5 requests in the last ms of a window, 5 in the first ms of the next.
template <class L>
static int boundaryTraffic() {
    Fixture<L> f;
    f.clock.set(59999);
    int allowed = f.burst(5);
    f.clock.set(60000);
    allowed += f.burst(5);
    return allowed;
}

TEST_CASE("Comparison: boundary traffic, limit 5 per 60s") {
    CHECK(boundaryTraffic<FixedWindow>() == 10);          // the flaw
    CHECK(boundaryTraffic<SlidingWindowLog>() == 5);
    CHECK(boundaryTraffic<SlidingWindowCounter>() == 5);
    CHECK(boundaryTraffic<TokenBucket>() == 5);
}