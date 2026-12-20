#include <algorithm>
#include <map>
#include "mini_test.h"
#include "rateguard/workload.h"

using namespace rg;

static bool sameWorkload(const Workload& a, const Workload& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].time() != b[i].time() || a[i].client() != b[i].client()) return false;
    return true;
}

static bool throwsInvalid(const WorkloadConfig& cfg) {
    try { WorkloadGenerator::generate(cfg); } catch (const std::invalid_argument&) { return true; }
    return false;
}

TEST_CASE("Workload: same seed gives an identical workload (all patterns)") {
    for (Pattern p : {Pattern::Steady, Pattern::Burst, Pattern::Boundary}) {
        WorkloadConfig cfg = WorkloadConfig().clients(10).requests(1000).pattern(p).seed(123).skewed(true);
        CHECK(sameWorkload(WorkloadGenerator::generate(cfg), WorkloadGenerator::generate(cfg)));
    }
}

TEST_CASE("Workload: a different seed gives a different workload") {
    WorkloadConfig a = WorkloadConfig().clients(10).requests(1000).pattern(Pattern::Burst).seed(1);
    WorkloadConfig b = WorkloadConfig(a).seed(2);
    CHECK(!sameWorkload(WorkloadGenerator::generate(a), WorkloadGenerator::generate(b)));
}

TEST_CASE("Workload: request count, time order, time range and client range are valid") {
    for (Pattern p : {Pattern::Steady, Pattern::Burst, Pattern::Boundary}) {
        WorkloadConfig cfg = WorkloadConfig().clients(7).requests(500).windowMs(1000).windows(10).pattern(p).seed(9);
        Workload w = WorkloadGenerator::generate(cfg);
        CHECK(w.size() == 500);
        CHECK(w.clientCount() == 7);
        bool sorted = true, inRange = true, clientsOk = true;
        for (std::size_t i = 0; i < w.size(); ++i) {
            if (i > 0 && w[i].time() < w[i - 1].time()) sorted = false;
            if (w[i].time() < 0 || w[i].time() >= cfg.durationMs()) inRange = false;
            if (w[i].client() < 0 || w[i].client() >= 7) clientsOk = false;
        }
        CHECK(sorted);
        CHECK(inRange);
        CHECK(clientsOk);
    }
}

TEST_CASE("Workload: steady traffic is evenly spaced") {
    WorkloadConfig cfg = WorkloadConfig().clients(1).requests(100).windowMs(1000).windows(10).pattern(Pattern::Steady);
    Workload w = WorkloadGenerator::generate(cfg);
    bool even = true;
    for (std::size_t i = 0; i < w.size(); ++i)
        if (w[i].time() != static_cast<TimeMs>(i) * 100) even = false;
    CHECK(even);
}

TEST_CASE("Workload: burst traffic is packed into short bursts, one per window") {
    WorkloadConfig cfg = WorkloadConfig().clients(3).requests(1000).windowMs(1000).windows(10).pattern(Pattern::Burst).seed(5);
    Workload w = WorkloadGenerator::generate(cfg);
    const TimeMs span = 10;  // 1% of the window
    std::map<TimeMs, std::pair<TimeMs, TimeMs>> range;  // window index -> (min, max time)
    std::map<TimeMs, int> count;
    for (std::size_t i = 0; i < w.size(); ++i) {
        TimeMs win = w[i].time() / 1000;
        auto it = range.find(win);
        if (it == range.end()) range[win] = {w[i].time(), w[i].time()};
        else { it->second.first = std::min(it->second.first, w[i].time()); it->second.second = std::max(it->second.second, w[i].time()); }
        ++count[win];
    }
    CHECK(range.size() == 10);
    bool tight = true, balanced = true;
    for (const auto& kv : range) if (kv.second.second - kv.second.first >= span) tight = false;
    for (const auto& kv : count) if (kv.second != 100) balanced = false;
    CHECK(tight);
    CHECK(balanced);
}

TEST_CASE("Workload: boundary traffic sits right next to odd window edges") {
    WorkloadConfig cfg = WorkloadConfig().clients(2).requests(1000).windowMs(60000).windows(10).pattern(Pattern::Boundary).seed(3);
    Workload w = WorkloadGenerator::generate(cfg);
    bool nearOddEdge = true;
    int before = 0, after = 0;
    for (std::size_t i = 0; i < w.size(); ++i) {
        TimeMs t = w[i].time();
        TimeMs edgeIndex = (t + 30000) / 60000;           // nearest multiple of the window
        TimeMs distance = t - edgeIndex * 60000;
        if (edgeIndex % 2 != 1 || distance < -50 || distance > 49) nearOddEdge = false;
        if (distance < 0) ++before; else ++after;
    }
    CHECK(nearOddEdge);
    CHECK(before == after);                                // half before, half after the edge
}

TEST_CASE("Workload: skew sends most traffic to the heavy clients") {
    WorkloadConfig cfg = WorkloadConfig().clients(10).requests(10000).skewed(true).seed(11);
    Workload w = WorkloadGenerator::generate(cfg);
    int heavy = 0;                                         // clients 0 and 1 are the heavy 20%
    for (std::size_t i = 0; i < w.size(); ++i) if (w[i].client() < 2) ++heavy;
    CHECK(heavy > 7000);                                   // expected about 8000
    WorkloadConfig even = WorkloadConfig(cfg).skewed(false);
    Workload we = WorkloadGenerator::generate(even);
    int heavyEven = 0;
    for (std::size_t i = 0; i < we.size(); ++i) if (we[i].client() < 2) ++heavyEven;
    CHECK(heavyEven < 3000);                               // expected about 2000
}

TEST_CASE("Workload: invalid configs are rejected") {
    CHECK(throwsInvalid(WorkloadConfig().clients(0)));
    CHECK(throwsInvalid(WorkloadConfig().requests(0)));
    CHECK(throwsInvalid(WorkloadConfig().limit(0)));
    CHECK(throwsInvalid(WorkloadConfig().windowMs(0)));
    CHECK(throwsInvalid(WorkloadConfig().windows(1)));
}

TEST_CASE("Workload: registerClients registers every virtual client") {
    Workload w = WorkloadGenerator::generate(WorkloadConfig().clients(4).requests(10).limit(7).windowMs(2000));
    ClientManager cm;
    w.registerClients(cm);
    CHECK(cm.size() == 4);
    const Config* c = cm.find("client-3");
    CHECK(c != nullptr);
    if (c) { CHECK(c->limit() == 7); CHECK(c->windowMs() == 2000); }
}

TEST_CASE("Workload: pattern names round-trip") {
    Pattern p = Pattern::Steady;
    CHECK(parsePattern("burst", p) && p == Pattern::Burst);
    CHECK(parsePattern("boundary", p) && p == Pattern::Boundary);
    CHECK(parsePattern("steady", p) && p == Pattern::Steady);
    CHECK(!parsePattern("nope", p));
}

TEST_CASE("Rng: uniform(0) returns 0 instead of dividing by zero") {
    Rng rng(1);
    CHECK(rng.uniform(0) == 0);
    CHECK(rng.uniform(1) == 0);
}
