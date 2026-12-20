#include "mini_test.h"
#include "rateguard/circular_buffer.h"

using namespace rg;

TEST_CASE("CircularBuffer: capacity zero is refused") {
    bool threw = false;
    try { CircularBuffer<int> b(0); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
}

TEST_CASE("CircularBuffer: keeps insertion order until full") {
    CircularBuffer<int> b(4);
    CHECK(b.empty());
    b.push(10); b.push(20); b.push(30);
    CHECK(b.size() == 3);
    CHECK(!b.full());
    CHECK(b.at(0) == 10);
    CHECK(b.at(2) == 30);
    b.push(40);
    CHECK(b.full());
}

TEST_CASE("CircularBuffer: when full, the oldest item is overwritten") {
    CircularBuffer<int> b(3);
    for (int i = 1; i <= 5; ++i) b.push(i);   // 1,2,3 then 4 and 5 push out 1 and 2
    CHECK(b.size() == 3);
    CHECK(b.at(0) == 3);
    CHECK(b.at(1) == 4);
    CHECK(b.at(2) == 5);
}

TEST_CASE("CircularBuffer: wraps around many times and stays correct") {
    CircularBuffer<int> b(5);
    for (int i = 0; i < 1000; ++i) b.push(i);
    bool ok = b.size() == 5;
    for (std::size_t i = 0; i < 5; ++i) if (b.at(i) != 995 + static_cast<int>(i)) ok = false;
    CHECK(ok);
}

TEST_CASE("CircularBuffer: capacity one, out-of-range access and clear") {
    CircularBuffer<int> b(1);
    b.push(1); b.push(2);
    CHECK(b.size() == 1);
    CHECK(b.at(0) == 2);
    bool threw = false;
    try { b.at(1); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    b.clear();
    CHECK(b.empty());
    b.push(9);
    CHECK(b.at(0) == 9);
}