#include <algorithm>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include "rateguard/cli_args.h"
#include "rateguard/limiter_factory.h"
#include "rateguard/simulator.h"
#include "rateguard/workload.h"

static void printUsage() {
    std::cout <<
        "RateGuard simulator: replay one generated workload through the rate-limiting algorithms.\n\n"
        "Usage: rateguard_sim [options]\n"
        "  --pattern  steady | burst | boundary     (default steady)\n"
        "  --algo     all | fixed | log | counter | bucket   (default all)\n"
        "  --clients  number of virtual clients     (default 10)\n"
        "  --requests total requests                (default 10000)\n"
        "  --limit    max requests per window       (default 50)\n"
        "  --window-ms window length in ms          (default 60000)\n"
        "  --windows  windows of simulated time     (default 10, minimum 2)\n"
        "  --seed     random seed                   (default 42)\n"
        "  --skew     20% of clients send 80% of traffic\n"
        "  --help     show this message\n";
}

int main(int argc, char** argv) {
    using namespace rg;
    try {
        CliArgs args(argc, argv);
        const std::vector<std::string> known = {"pattern", "algo", "clients", "requests", "limit",
                                                "window-ms", "windows", "seed", "skew", "help"};
        const auto bad = args.unknownFlags(known);
        if (!bad.empty()) throw std::invalid_argument("unknown option --" + bad[0] + " (try --help)");
        if (!args.duplicates().empty()) throw std::invalid_argument("--" + args.duplicates()[0] + " was given more than once");
        if (!args.stray().empty()) throw std::invalid_argument("unexpected argument '" + args.stray()[0] + "' (try --help)");
        if (args.flag("help")) { printUsage(); return 0; }

        Pattern pattern = Pattern::Steady;
        const std::string patternText = args.getString("pattern", "steady");
        if (!parsePattern(patternText, pattern))
            throw std::invalid_argument("--pattern must be steady, burst or boundary, got '" + patternText + "'");

        WorkloadConfig cfg;
        // Ranges are checked BEFORE narrowing to int, so a huge number is an error, not a silent wrap-around.
        cfg.clients(static_cast<int>(args.getIntInRange("clients", cfg.clients(), 1, 1000000)))
           .requests(static_cast<int>(args.getIntInRange("requests", cfg.requests(), 1, 50000000)))
           .limit(static_cast<int>(args.getIntInRange("limit", cfg.limit(), 1, 2147483647)))
           .windowMs(args.getIntInRange("window-ms", cfg.windowMs(), 1, 86400000LL * 365))
           .windows(static_cast<int>(args.getIntInRange("windows", cfg.windows(), 2, 100000)))
           .seed(static_cast<uint64_t>(args.getInt("seed", static_cast<long long>(cfg.seed()))))
           .skewed(args.flag("skew"))
           .pattern(pattern);

        const std::string algo = args.getString("algo", "all");
        std::vector<std::string> chosen;
        if (algo == "all") chosen = LimiterFactory::names();
        else chosen.push_back(algo);
        for (const std::string& name : chosen) {
            const std::vector<std::string> valid = LimiterFactory::names();
            if (std::find(valid.begin(), valid.end(), name) == valid.end())
                throw std::invalid_argument("--algo must be all, fixed, log, counter or bucket, got '" + name + "'");
        }

        const Workload workload = WorkloadGenerator::generate(cfg);
        ClientManager cm;
        workload.registerClients(cm);

        std::cout << "Workload: pattern=" << patternName(cfg.pattern())
                  << " clients=" << cfg.clients() << " requests=" << cfg.requests()
                  << " limit=" << cfg.limit() << "/" << cfg.windowMs() << "ms"
                  << " windows=" << cfg.windows() << " seed=" << cfg.seed()
                  << " skew=" << (cfg.skewed() ? "on" : "off") << "\n"
                  << "The same workload is replayed through every algorithm.\n\n";

        std::cout << std::left << std::setw(24) << "Algorithm"
                  << std::right << std::setw(10) << "Total" << std::setw(10) << "Allowed"
                  << std::setw(10) << "Rejected" << std::setw(10) << "Accept%" << std::setw(10) << "Reject%" << "\n"
                  << std::string(74, '-') << "\n";

        for (const std::string& name : chosen) {
            std::unique_ptr<RateLimiter> limiter = LimiterFactory::create(name, cm);
            const SimResult r = Simulator::run(*limiter, workload);
            std::cout << std::left << std::setw(24) << r.algorithm()
                      << std::right << std::setw(10) << r.total() << std::setw(10) << r.allowed()
                      << std::setw(10) << r.rejected()
                      << std::setw(9) << std::fixed << std::setprecision(1) << r.allowedPercent() << "%"
                      << std::setw(9) << r.rejectedPercent() << "%\n";
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}