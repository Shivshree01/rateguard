#include "mini_test.h"
#include "rateguard/cli_args.h"

using namespace rg;

static CliArgs parse(std::vector<const char*> tokens) {
    tokens.insert(tokens.begin(), "prog");
    return CliArgs(static_cast<int>(tokens.size()), tokens.data());
}

TEST_CASE("CliArgs: values, switches and defaults") {
    CliArgs a = parse({"--clients", "20", "--pattern", "burst", "--skew"});
    CHECK(a.getInt("clients", 10) == 20);
    CHECK(a.getString("pattern", "steady") == "burst");
    CHECK(a.flag("skew"));
    CHECK(!a.flag("help"));
    CHECK(a.getInt("requests", 10000) == 10000);            // not given: fallback
    CHECK(a.getString("algo", "all") == "all");
}

TEST_CASE("CliArgs: a switch followed by another flag keeps both") {
    CliArgs a = parse({"--skew", "--seed", "7"});
    CHECK(a.flag("skew"));
    CHECK(a.getInt("seed", 0) == 7);
}

TEST_CASE("CliArgs: bad numbers throw") {
    CliArgs a = parse({"--clients", "abc", "--limit", "5x"});
    bool t1 = false, t2 = false;
    try { a.getInt("clients", 1); } catch (const std::invalid_argument&) { t1 = true; }
    try { a.getInt("limit", 1); } catch (const std::invalid_argument&) { t2 = true; }
    CHECK(t1);
    CHECK(t2);
}

TEST_CASE("CliArgs: unknown flags and stray words are detected") {
    CliArgs a = parse({"--client", "5", "oops"});
    auto bad = a.unknownFlags({"clients", "requests"});
    CHECK(bad.size() == 1);
    CHECK(bad[0] == "client");
    CHECK(a.stray().size() == 1);
}

TEST_CASE("CliArgs: negative numbers are values, not flags") {
    CliArgs a = parse({"--limit", "-5"});
    CHECK(a.getInt("limit", 0) == -5);
}

TEST_CASE("CliArgs: getIntInRange rejects values outside the range (no silent narrowing)") {
    CliArgs a = parse({"--clients", "4294967297", "--limit", "0", "--seed", "5"});
    bool t1 = false, t2 = false, ok = true;
    try { a.getIntInRange("clients", 10, 1, 1000000); } catch (const std::invalid_argument&) { t1 = true; }
    try { a.getIntInRange("limit", 50, 1, 2147483647); } catch (const std::invalid_argument&) { t2 = true; }
    try { ok = a.getIntInRange("seed", 42, 0, 100) == 5; } catch (const std::invalid_argument&) { ok = false; }
    CHECK(t1);
    CHECK(t2);
    CHECK(ok);
    CHECK(a.getIntInRange("requests", 10000, 1, 50) == 10000);   // not given: fallback is not range-checked
}

TEST_CASE("CliArgs: a flag with no value is an error for getString, not a silent default") {
    CliArgs a = parse({"--pattern"});
    bool threw = false;
    try { a.getString("pattern", "steady"); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    CHECK(a.getString("algo", "all") == "all");                  // flag absent: default still works
}

TEST_CASE("CliArgs: a flag given twice is reported") {
    CliArgs a = parse({"--limit", "5", "--skew", "--limit", "6"});
    CHECK(a.duplicates().size() == 1);
    CHECK(a.duplicates()[0] == "limit");
    CHECK(parse({"--limit", "5"}).duplicates().empty());
}
