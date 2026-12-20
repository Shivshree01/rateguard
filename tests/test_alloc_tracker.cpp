#include <cstdint>
#include <new>
#include "mini_test.h"
#include "rateguard/alloc_hooks.h"   // exactly one .cpp of the test program: turns the counters on

using namespace rg;

// We call operator new/delete directly: the compiler may skip a plain `new`/`delete` pair it can prove
// is unused, but it may not skip an explicit call to the allocation function.

TEST_CASE("AllocTracker: counts bytes while alive and frees them on delete") {
    AllocTracker::reset();
    void* p = ::operator new(4000);
    CHECK(AllocTracker::peakBytes() >= 4000);
    CHECK(AllocTracker::liveBytes() >= 4000);
    CHECK(AllocTracker::allocCount() >= 1);
    ::operator delete(p);
    CHECK(AllocTracker::liveBytes() == 0);
    CHECK(AllocTracker::peakBytes() >= 4000);       // the peak is remembered after the free
}

TEST_CASE("AllocTracker: peak is the highest simultaneous total") {
    AllocTracker::reset();
    void* a = ::operator new(1000);
    void* b = ::operator new(2000);
    ::operator delete(a);
    void* c = ::operator new(500);
    CHECK(AllocTracker::peakBytes() >= 3000);
    CHECK(AllocTracker::peakBytes() < 3500);        // 1000+2000 was the max; 2000+500 is smaller
    ::operator delete(b);
    ::operator delete(c);
    CHECK(AllocTracker::liveBytes() == 0);
}

TEST_CASE("AllocTracker: reset starts a fresh measurement") {
    void* before = ::operator new(1500);             // allocated BEFORE the reset
    AllocTracker::reset();
    CHECK(AllocTracker::peakBytes() == 0);
    CHECK(AllocTracker::liveBytes() == 0);
    ::operator delete(before);                       // freeing old memory must not create negative values
    CHECK(AllocTracker::liveBytes() == 0);
    CHECK(AllocTracker::peakBytes() == 0);
}

TEST_CASE("AllocTracker: array and nothrow forms are tracked too") {
    AllocTracker::reset();
    void* arr = ::operator new[](800);
    void* nt = ::operator new(600, std::nothrow);
    CHECK(AllocTracker::liveBytes() >= 1400);
    ::operator delete[](arr);
    ::operator delete(nt, std::nothrow);
    CHECK(AllocTracker::liveBytes() == 0);
}

TEST_CASE("AllocTracker: a request so big that size + header would wrap around fails cleanly") {
    AllocTracker::reset();
    void* p = ::operator new(SIZE_MAX, std::nothrow);              // must be nullptr, not a tiny block
    CHECK(p == nullptr);
    bool threw = false;
    try { void* big = ::operator new(SIZE_MAX - 8); ::operator delete(big); } catch (const std::bad_alloc&) { threw = true; }
    CHECK(threw);
    CHECK(AllocTracker::liveBytes() == 0);
}
