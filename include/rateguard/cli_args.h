#pragma once
#include <algorithm>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace rg {

// Minimal command-line parser for flags like:  --clients 20 --pattern burst --skew
// A flag followed by a value stores that value; a flag followed by another flag (or nothing) is a switch.
class CliArgs {
    std::map<std::string, std::string> values_;
    std::vector<std::string> stray_;  // tokens that were not part of any --flag
    std::vector<std::string> duplicates_;  // flags typed more than once

public:
    CliArgs(int argc, const char* const* argv) {
        for (int i = 1; i < argc; ++i) {
            const std::string tok = argv[i];
            if (tok.rfind("--", 0) == 0 && tok.size() > 2) {
                const std::string name = tok.substr(2);
                if (values_.count(name) > 0) duplicates_.push_back(name);
                if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) values_[name] = argv[++i];
                else values_[name] = "";
            } else {
                stray_.push_back(tok);
            }
        }
    }

    bool has(const std::string& name) const { return values_.count(name) > 0; }
    bool flag(const std::string& name) const { return has(name); }

    // Returns the fallback if the flag was not given. Throws std::invalid_argument if the flag was
    // given with no value (e.g. "--pattern" at the end), instead of silently using the default.
    std::string getString(const std::string& name, const std::string& fallback) const {
        auto it = values_.find(name);
        if (it == values_.end()) return fallback;
        if (it->second.empty()) throw std::invalid_argument("--" + name + " expects a value");
        return it->second;
    }

    // Throws std::invalid_argument if the flag is present but is not a whole number.
    long long getInt(const std::string& name, long long fallback) const {
        auto it = values_.find(name);
        if (it == values_.end()) return fallback;
        const std::string& text = it->second;
        try {
            std::size_t used = 0;
            long long v = std::stoll(text, &used);
            if (used != text.size()) throw std::invalid_argument("");
            return v;
        } catch (const std::exception&) {
            throw std::invalid_argument("--" + name + " expects a whole number, got '" + text + "'");
        }
    }

    // Like getInt, but also throws if the number is outside [lo, hi]. Use this before narrowing to
    // int, so a huge value is reported instead of silently wrapping around to something small.
    long long getIntInRange(const std::string& name, long long fallback, long long lo, long long hi) const {
        const long long v = getInt(name, fallback);
        if (has(name) && (v < lo || v > hi))
            throw std::invalid_argument("--" + name + " must be between " + std::to_string(lo) + " and " +
                                        std::to_string(hi) + ", got " + std::to_string(v));
        return v;
    }

    const std::vector<std::string>& stray() const { return stray_; }
    const std::vector<std::string>& duplicates() const { return duplicates_; }

    // Flags the user typed that are not in the allowed list (catches typos like --client).
    std::vector<std::string> unknownFlags(const std::vector<std::string>& allowed) const {
        std::vector<std::string> bad;
        for (const auto& kv : values_)
            if (std::find(allowed.begin(), allowed.end(), kv.first) == allowed.end()) bad.push_back(kv.first);
        return bad;
    }
};

}  // namespace rg