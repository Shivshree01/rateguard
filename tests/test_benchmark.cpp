#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "mini_test.h"
#include "rateguard/benchmark.h"
#include "rateguard/report.h"
#include "rateguard/sorting.h"

using namespace rg;

static Workload makeWorkload(Pattern p, int requests, int clients = 5, int limit = 50) {
    return WorkloadGenerator::generate(WorkloadConfig().clients(clients).requests(requests).limit(limit).pattern(p).seed(3));
}

TEST_CASE("Benchmark: allowed/rejected counts match a plain simulator run") {
    Workload w = makeWorkload(Pattern::Burst, 2000);
    for (const std::string& name : LimiterFactory::names()) {
        ClientManager cm;
        w.registerClients(cm);
        auto limiter = LimiterFactory::create(name, cm);
        SimResult expected = Simulator::run(*limiter, w);
        BenchResult got = Benchmark::run(name, w, 2, 0);
        CHECK(got.allowed() == expected.allowed());
        CHECK(got.rejected() == expected.rejected());
        CHECK(got.requests() == 2000);
        CHECK(got.algorithm() == expected.algorithm());
        CHECK(got.pattern() == "burst");
    }
}

TEST_CASE("Benchmark: derived metrics are consistent") {
    BenchResult r = Benchmark::run("fixed", makeWorkload(Pattern::Steady, 1000), 3, 1);
    CHECK(r.medianNs() > 0.0);
    CHECK(r.throughput() > 0.0);
    CHECK(r.latencyNs() * 1000.0 > r.medianNs() * 0.999);
    CHECK(r.latencyNs() * 1000.0 < r.medianNs() * 1.001);
    CHECK(r.allowedPercent() >= 0.0 && r.allowedPercent() <= 100.0);
}

TEST_CASE("Benchmark: derived metrics from known numbers") {
    BenchResult r("X", "steady", 1000, 400, 600, 2e6, 2048);   // 2 ms for 1000 requests
    CHECK(r.totalMs() == 2.0);
    CHECK(r.latencyNs() == 2000.0);
    CHECK(r.throughput() == 500000.0);
    CHECK(r.allowedPercent() == 40.0);
    CHECK(r.peakKb() == 2.0);
}

TEST_CASE("Benchmark: sliding window log uses more memory than fixed window") {
    Workload w = makeWorkload(Pattern::Steady, 20000, 10, 100);   // each client sends 200 per window, limit 100
    BenchResult fixed = Benchmark::run("fixed", w, 1, 0);
    BenchResult log = Benchmark::run("log", w, 1, 0);
    CHECK(fixed.peakBytes() > 0);                                  // hooks are linked into the test program
    CHECK(log.peakBytes() > fixed.peakBytes());
}

TEST_CASE("Benchmark: ranking by throughput puts the fastest first") {
    std::vector<BenchResult> rows = {
        BenchResult("slow", "steady", 1000, 1, 1, 9e6, 0),
        BenchResult("fast", "steady", 1000, 1, 1, 1e6, 0),
        BenchResult("mid", "steady", 1000, 1, 1, 4e6, 0)};
    auto ranked = mergeSorted(rows, [](const BenchResult& a, const BenchResult& b) { return a.throughput() > b.throughput(); });
    CHECK(ranked[0].algorithm() == "fast");
    CHECK(ranked[1].algorithm() == "mid");
    CHECK(ranked[2].algorithm() == "slow");
}

TEST_CASE("Report: CSV header and row format") {
    BenchResult r("FixedWindow", "burst", 100, 40, 60, 1.5e6, 4096);
    CHECK(Report::csvHeader() == "pattern,algorithm,requests,allowed,rejected,accept_pct,median_ms,latency_ns,throughput_rps,peak_bytes");
    CHECK(Report::csvLine(r) == "burst,FixedWindow,100,40,60,40.00,1.5000,15000.0,66666.7,4096");
}

TEST_CASE("Report: CSV file is written with a header plus one line per result") {
    const std::string path = "rg_report_test.csv";
    std::vector<BenchResult> rows = {BenchResult("A", "steady", 10, 5, 5, 1e3, 0), BenchResult("B", "burst", 10, 5, 5, 1e3, 0)};
    CHECK(Report::writeCsv(path, rows));
    std::ifstream in(path);
    std::string line;
    int lines = 0;
    while (std::getline(in, line)) ++lines;
    in.close();
    std::remove(path.c_str());
    CHECK(lines == 3);
    CHECK(!Report::writeCsv("no_such_folder_xyz/out.csv", rows));
}

TEST_CASE("Benchmark: an unknown algorithm name throws instead of crashing") {
    bool threw = false;
    try { Benchmark::run("nope", makeWorkload(Pattern::Steady, 100), 1, 0); }
    catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
}

TEST_CASE("Report: printTable leaves the stream's formatting as it found it") {
    std::ostringstream out;
    out << std::setprecision(3);
    const std::ios_base::fmtflags before = out.flags();
    std::vector<BenchResult> rows = {BenchResult("A", "steady", 10, 5, 5, 1e3, 2048)};
    Report::printTable(out, rows);
    CHECK(out.flags() == before);
    CHECK(out.precision() == 3);
    CHECK(out.str().find("A") != std::string::npos);
}
