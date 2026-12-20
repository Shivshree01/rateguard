#pragma once
#include <fstream>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>
#include "benchmark.h"

namespace rg {

class Report {
public:
    static std::string csvHeader() {
        return "pattern,algorithm,requests,allowed,rejected,accept_pct,median_ms,latency_ns,throughput_rps,peak_bytes";
    }

    static std::string csvLine(const BenchResult& r) {
        std::ostringstream out;
        out << r.pattern() << ',' << r.algorithm() << ',' << r.requests() << ',' << r.allowed() << ',' << r.rejected()
            << std::fixed << std::setprecision(2) << ',' << r.allowedPercent()
            << std::setprecision(4) << ',' << r.totalMs()
            << std::setprecision(1) << ',' << r.latencyNs() << ',' << r.throughput()
            << ',' << r.peakBytes();
        return out.str();
    }

    // Returns false if the file could not be written.
    static bool writeCsv(const std::string& path, const std::vector<BenchResult>& results) {
        std::ofstream file(path);
        if (!file) return false;
        file << csvHeader() << "\n";
        for (const BenchResult& r : results) file << csvLine(r) << "\n";
        file.close();                  // a failed flush on close would otherwise go unnoticed
        return !file.fail();
    }

    // Prints one comparison table. Rows are printed in the order given (caller sorts them).
    // The stream's formatting (alignment, precision, fixed) is restored afterwards.
    static void printTable(std::ostream& out, const std::vector<BenchResult>& rows) {
        const std::ios_base::fmtflags savedFlags = out.flags();
        const std::streamsize savedPrecision = out.precision();
        out << std::left << std::setw(6) << "Rank" << std::setw(24) << "Algorithm"
            << std::right << std::setw(10) << "Allowed" << std::setw(9) << "Accept%"
            << std::setw(12) << "Time(ms)" << std::setw(14) << "Latency(ns)"
            << std::setw(16) << "Throughput(M/s)" << std::setw(13) << "Memory(KB)" << "\n"
            << std::string(104, '-') << "\n";
        int rank = 1;
        for (const BenchResult& r : rows) {
            out << std::left << std::setw(6) << rank++ << std::setw(24) << r.algorithm()
                << std::right << std::setw(10) << r.allowed()
                << std::setw(8) << std::fixed << std::setprecision(1) << r.allowedPercent() << "%"
                << std::setw(12) << std::setprecision(3) << r.totalMs()
                << std::setw(14) << std::setprecision(1) << r.latencyNs()
                << std::setw(16) << std::setprecision(2) << r.throughput() / 1e6
                << std::setw(13) << std::setprecision(1) << r.peakKb() << "\n";
        }
        out.flags(savedFlags);
        out.precision(savedPrecision);
    }
};

}  // namespace rg