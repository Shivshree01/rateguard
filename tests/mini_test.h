#pragma once
// Tiny single-header test framework so the project builds with zero downloads.
// API is doctest-like (TEST_CASE / CHECK), so swapping to doctest later is easy.
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace mt {

class Case {
public:
    Case(std::string n, std::function<void()> f) : name(std::move(n)), fn(std::move(f)) {}
    std::string name;
    std::function<void()> fn;
};

class Registry {
public:
    static std::vector<Case>& cases() { static std::vector<Case> r; return r; }
    static int& failures() { static int f = 0; return f; }
};

class Registrar {
public:
    Registrar(const char* name, std::function<void()> fn) { Registry::cases().emplace_back(name, fn); }
};

}  // namespace mt

#define MT_CAT2(a, b) a##b
#define MT_CAT(a, b) MT_CAT2(a, b)
#define TEST_CASE(name) \
    static void MT_CAT(test_fn_, __LINE__)(); \
    static mt::Registrar MT_CAT(test_reg_, __LINE__)(name, MT_CAT(test_fn_, __LINE__)); \
    static void MT_CAT(test_fn_, __LINE__)()
#define CHECK(expr) \
    do { if (!(expr)) { ++mt::Registry::failures(); \
        std::cerr << "    FAIL " << __FILE__ << ":" << __LINE__ << "  " #expr "\n"; } } while (0)

#ifdef MT_MAIN
int main() {
    int failedCases = 0;
    for (auto& c : mt::Registry::cases()) {
        int before = mt::Registry::failures();
        c.fn();
        bool ok = mt::Registry::failures() == before;
        std::cout << (ok ? "[ PASS ] " : "[ FAIL ] ") << c.name << "\n";
        if (!ok) ++failedCases;
    }
    std::cout << "\n" << (mt::Registry::cases().size() - failedCases) << "/"
              << mt::Registry::cases().size() << " tests passed\n";
    return failedCases ? 1 : 0;
}
#endif