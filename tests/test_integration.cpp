#include <string>
#include "mini_test.h"
#include "rateguard/fixed_window.h"
#include "rateguard/limiter_factory.h"
#include "rateguard/request_processor.h"
#include "rateguard/traffic_logger.h"

using namespace rg;

// The spec's integration flow: register a client, configure its limit, send requests,
// verify allow/reject decisions, check the recorded statistics, confirm the HTTP status mapping.

TEST_CASE("Integration: DemoStore example from the project spec") {
    ClientManager cm;
    CHECK(cm.registerClient("DemoStore", {5, 60000}));
    FakeClock clock;
    FixedWindow limiter(cm);
    TrafficLogger logger;
    RequestProcessor proc(limiter, clock, logger);

    for (int i = 0; i < 5; ++i) CHECK(proc.handle("DemoStore").httpStatus() == 200);
    CHECK(proc.handle("DemoStore").httpStatus() == 429);
    CHECK(proc.handle("DemoStore").httpStatus() == 429);

    const ClientStats* s = logger.statsFor("DemoStore");
    CHECK(s != nullptr);
    if (s) { CHECK(s->allowed() == 5); CHECK(s->rejected() == 2); CHECK(s->total() == 7); }
    CHECK(logger.allowed() == 5);
    CHECK(logger.rejected() == 2);

    clock.advance(60000);                                   // next window: accepted again
    CHECK(proc.handle("DemoStore").httpStatus() == 200);
    CHECK(logger.allowed() == 6);
}

TEST_CASE("Integration: unknown API key gets 401 and is counted but not tracked per client") {
    ClientManager cm;
    cm.registerClient("real", {5, 60000});
    FakeClock clock;
    FixedWindow limiter(cm);
    TrafficLogger logger;
    RequestProcessor proc(limiter, clock, logger);

    Response r = proc.handle("ghost");
    CHECK(r.httpStatus() == 401);
    CHECK(r.decision() == Decision::UnknownClient);
    CHECK(!r.allowed());
    CHECK(logger.unknown() == 1);
    CHECK(logger.statsFor("ghost") == nullptr);
    CHECK(logger.total() == 1);
}

TEST_CASE("Integration: every algorithm gives 200 x5 then 429 through the processor") {
    for (const std::string& name : LimiterFactory::names()) {
        ClientManager cm;
        cm.registerClient("A", {5, 60000});
        FakeClock clock;
        auto limiter = LimiterFactory::create(name, cm);
        TrafficLogger logger;
        RequestProcessor proc(*limiter, clock, logger);
        int ok = 0;
        for (int i = 0; i < 5; ++i) ok += proc.handle("A").httpStatus() == 200;
        CHECK(ok == 5);
        CHECK(proc.handle("A").httpStatus() == 429);
    }
}

TEST_CASE("Integration: clients are tracked independently in the logger") {
    ClientManager cm;
    cm.registerClient("A", {1, 1000});
    cm.registerClient("B", {3, 1000});
    FakeClock clock;
    FixedWindow limiter(cm);
    TrafficLogger logger;
    RequestProcessor proc(limiter, clock, logger);
    for (int i = 0; i < 3; ++i) { proc.handle("A"); proc.handle("B"); }
    CHECK(logger.statsFor("A")->allowed() == 1);
    CHECK(logger.statsFor("A")->rejected() == 2);
    CHECK(logger.statsFor("B")->allowed() == 3);
    CHECK(logger.statsFor("B")->rejected() == 0);
}

TEST_CASE("Integration: recent history is bounded and keeps the newest entries") {
    ClientManager cm;
    cm.registerClient("A", {1000, 60000});
    FakeClock clock;
    FixedWindow limiter(cm);
    TrafficLogger logger(3);                                // remember only the last 3 events
    RequestProcessor proc(limiter, clock, logger);
    for (int i = 0; i < 10; ++i) { clock.set(i * 100); proc.handle("A"); }
    CHECK(logger.total() == 10);
    CHECK(logger.recent().size() == 3);
    CHECK(logger.recent().at(0).time() == 700);
    CHECK(logger.recent().at(2).time() == 900);
    CHECK(logger.recent().at(2).apiKey() == "A");
}

TEST_CASE("Response: decision to HTTP status mapping") {
    CHECK(Response(Decision::Allowed).httpStatus() == 200);
    CHECK(Response(Decision::RateLimited).httpStatus() == 429);
    CHECK(Response(Decision::UnknownClient).httpStatus() == 401);
}

TEST_CASE("Integration: a huge garbage API key is stored truncated in the history") {
    ClientManager cm;
    cm.registerClient("real", {5, 60000});
    FakeClock clock;
    FixedWindow limiter(cm);
    TrafficLogger logger(10);
    RequestProcessor proc(limiter, clock, logger);
    const std::string garbage(100000, 'x');
    CHECK(proc.handle(garbage).httpStatus() == 401);
    CHECK(logger.recent().size() == 1);
    CHECK(logger.recent().at(0).apiKey().size() == TrafficLogger::kMaxLoggedKeyLength);
    CHECK(logger.statsFor(garbage) == nullptr);
    proc.handle("real");
    CHECK(logger.recent().at(1).apiKey() == "real");              // normal keys are stored in full
}
