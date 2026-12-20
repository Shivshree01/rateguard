#include "mini_test.h"
#include "rateguard/limiter_factory.h"
#include "rateguard/simulator.h"
#include "rateguard/workload.h"

using namespace rg;

static SimResult runAlgo(const std::string& name, const Workload& w) {
    ClientManager cm;
    w.registerClients(cm);
    auto limiter = LimiterFactory::create(name, cm);
    return Simulator::run(*limiter, w);
}

// 1 client, limit 5 per 60s, 5 boundary edges, 10 requests per edge (5 just before, 5 just after).
static Workload boundaryWorkload() {
    return WorkloadGenerator::generate(
        WorkloadConfig().clients(1).requests(50).limit(5).windowMs(60000).windows(10).pattern(Pattern::Boundary).seed(7));
}

TEST_CASE("Simulator: boundary traffic exposes the Fixed Window flaw") {
    Workload w = boundaryWorkload();
    SimResult fixed = runAlgo("fixed", w), log = runAlgo("log", w), counter = runAlgo("counter", w), bucket = runAlgo("bucket", w);
    CHECK(fixed.allowed() == 50);      // every request slips through: 2x the limit at each edge
    CHECK(log.allowed() == 25);        // exactly 5 per edge
    CHECK(bucket.allowed() == 25);
    CHECK(counter.allowed() >= 25);    // an estimate: may let at most one extra request per edge
    CHECK(counter.allowed() <= 30);
    CHECK(fixed.allowed() > counter.allowed());
}

TEST_CASE("Simulator: every request is accounted for") {
    Workload w = WorkloadGenerator::generate(WorkloadConfig().clients(20).requests(5000).skewed(true).pattern(Pattern::Burst).seed(21));
    for (const std::string& name : LimiterFactory::names()) {
        SimResult r = runAlgo(name, w);
        CHECK(r.total() == 5000);
        CHECK(r.allowed() + r.rejected() + r.unknown() == r.total());
        CHECK(r.unknown() == 0);
        CHECK(r.allowed() > 0);
        CHECK(r.rejected() > 0);
    }
}

TEST_CASE("Simulator: replaying the same workload twice gives the same result") {
    Workload w = WorkloadGenerator::generate(WorkloadConfig().clients(5).requests(2000).pattern(Pattern::Steady).seed(4));
    for (const std::string& name : LimiterFactory::names()) {
        SimResult a = runAlgo(name, w), b = runAlgo(name, w);
        CHECK(a.allowed() == b.allowed());
        CHECK(a.rejected() == b.rejected());
    }
}

TEST_CASE("Simulator: unregistered clients are counted as unknown") {
    Workload w = WorkloadGenerator::generate(WorkloadConfig().clients(3).requests(100));
    ClientManager empty;                                   // nobody registered
    auto limiter = LimiterFactory::create("fixed", empty);
    SimResult r = Simulator::run(*limiter, w);
    CHECK(r.unknown() == 100);
    CHECK(r.allowed() == 0);
    CHECK(r.rejected() == 0);
}

TEST_CASE("Simulator: percentages add up") {
    Workload w = WorkloadGenerator::generate(WorkloadConfig().clients(5).requests(1000).seed(8));
    SimResult r = runAlgo("fixed", w);
    double sum = r.allowedPercent() + r.rejectedPercent();
    CHECK(sum > 99.999 && sum < 100.001);
}

TEST_CASE("Factory: creates the four algorithms and rejects unknown names") {
    ClientManager cm;
    CHECK(LimiterFactory::names().size() == 4);
    for (const std::string& name : LimiterFactory::names()) CHECK(LimiterFactory::create(name, cm) != nullptr);
    CHECK(LimiterFactory::create("nope", cm) == nullptr);
    CHECK(std::string(LimiterFactory::create("bucket", cm)->name()) == "TokenBucket");
}