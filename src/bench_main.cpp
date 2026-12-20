#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "rateguard/alloc_hooks.h"   // exactly one .cpp per program: enables memory measurement
#include "rateguard/benchmark.h"
#include "rateguard/cli_args.h"
#include "rateguard/report.h"
#include "rateguard/sorting.h"

static void printUsage() {
    std::cout <<
        "RateGuard benchmark: runs every algorithm on identical workloads and compares them.\n\n"
        "Usage: rateguard_bench [options]\n"
        "  --patterns steady,burst,boundary | all   (default all)\n"
        "  --scales   comma list of request counts  (default 100,1000,10000,100000)\n"
        "  --repeats  timed samples, median reported (default 5)\n"
        "  --clients  virtual clients               (default 100)\n"
        "  --limit    max requests per window       (default 50)\n"
        "  --seed     random seed                   (default 42)\n"
        "  --skew     20% of clients send 80% of traffic\n"
        "  --csv      CSV output path, or 'off'     (default bench_results.csv)\n"
        "  --quick    scales 100,1000,10000 and 3 repeats\n"
        "  --million  also run 1,000,000 requests\n"
        "  --help     show this message\n"
        "Build with optimisation (-O2 / Release) for meaningful numbers.\n";
}

static std::vector<std::string> splitList(const std::string& text) {
    std::vector<std::string> out;
    std::stringstream ss(text);
    std::string tok;
    while (std::getline(ss, tok, ',')) if (!tok.empty()) out.push_back(tok);
    return out;
}

static std::string withCommas(std::size_t v) {
    std::string s = std::to_string(v);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
    return s;
}

int main(int argc, char** argv) {
    using namespace rg;
    try {
        CliArgs args(argc, argv);
        const std::vector<std::string> known = {"patterns", "scales", "repeats", "clients", "limit",
                                                "seed", "skew", "csv", "quick", "million", "help"};
        const auto bad = args.unknownFlags(known);
        if (!bad.empty()) throw std::invalid_argument("unknown option --" + bad[0] + " (try --help)");
        if (!args.duplicates().empty()) throw std::invalid_argument("--" + args.duplicates()[0] + " was given more than once");
        if (!args.stray().empty()) throw std::invalid_argument("unexpected argument '" + args.stray()[0] + "' (try --help)");
        if (args.flag("help")) { printUsage(); return 0; }

        const bool quick = args.flag("quick");
        std::vector<Pattern> patterns;
        const std::string patText = args.getString("patterns", "all");
        if (patText == "all") patterns = {Pattern::Steady, Pattern::Burst, Pattern::Boundary};
        else for (const std::string& name : splitList(patText)) {
            Pattern p;
            if (!parsePattern(name, p)) throw std::invalid_argument("--patterns: unknown pattern '" + name + "'");
            patterns.push_back(p);
        }

        std::vector<int> scales;
        for (const std::string& tok : splitList(args.getString("scales", quick ? "100,1000,10000" : "100,1000,10000,100000"))) {
            try { std::size_t used = 0; int v = std::stoi(tok, &used);
                  if (used != tok.size() || v <= 0 || v > 50000000) throw std::invalid_argument("");
                  scales.push_back(v); }
            catch (const std::exception&) { throw std::invalid_argument("--scales expects whole numbers from 1 to 50000000, got '" + tok + "'"); }
        }
        if (args.flag("million") && std::find(scales.begin(), scales.end(), 1000000) == scales.end()) scales.push_back(1000000);
        if (scales.empty() || patterns.empty()) throw std::invalid_argument("nothing to run");

        const int repeats = static_cast<int>(args.getIntInRange("repeats", quick ? 3 : 5, 1, 1000));
        const int clients = static_cast<int>(args.getIntInRange("clients", 100, 1, 1000000));
        const int limit = static_cast<int>(args.getIntInRange("limit", 50, 1, 2147483647));
        const uint64_t seed = static_cast<uint64_t>(args.getInt("seed", 42));
        const std::string csvPath = args.getString("csv", "bench_results.csv");

        std::vector<BenchResult> all;
        for (Pattern pattern : patterns) {
            for (int scale : scales) {
                const WorkloadConfig cfg = WorkloadConfig().clients(clients).requests(scale).limit(limit)
                                               .pattern(pattern).seed(seed).skewed(args.flag("skew"));
                const Workload workload = WorkloadGenerator::generate(cfg);

                std::vector<BenchResult> group;
                for (const std::string& algo : LimiterFactory::names())
                    group.push_back(Benchmark::run(algo, workload, repeats));
                all.insert(all.end(), group.begin(), group.end());

                // Rank by throughput, fastest first (our own stable merge sort).
                const std::vector<BenchResult> ranked = mergeSorted(group,
                    [](const BenchResult& a, const BenchResult& b) { return a.throughput() > b.throughput(); });
                const auto smallest = std::min_element(group.begin(), group.end(),
                    [](const BenchResult& a, const BenchResult& b) { return a.peakBytes() < b.peakBytes(); });

                std::cout << "\n== " << patternName(pattern) << " | " << withCommas(static_cast<std::size_t>(scale))
                          << " requests | clients=" << clients << " limit=" << limit << "/60000ms | seed=" << seed << " ==\n";
                Report::printTable(std::cout, ranked);
                std::cout << "Fastest: " << ranked.front().algorithm()
                          << " | Smallest memory: " << smallest->algorithm() << "\n";
            }
        }

        std::cout << "\nNotes:\n"
                  << " * Every algorithm replays the identical workload. A higher Allowed count does not mean a better\n"
                  << "   algorithm: each one enforces a different rule (see README).\n"
                  << " * Time covers the whole replay (median of " << repeats << " samples) and includes creating per-client state.\n"
                  << " * Memory is the peak heap used by the algorithm's own state, counted by an operator new hook.\n";

        if (csvPath != "off") {
            if (Report::writeCsv(csvPath, all)) std::cout << "CSV written to " << csvPath << "\n";
            else std::cerr << "Warning: could not write " << csvPath << "\n";
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}