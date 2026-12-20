#include <algorithm>
#include <utility>
#include <vector>
#include "mini_test.h"
#include "rateguard/rng.h"
#include "rateguard/sorting.h"

using namespace rg;

TEST_CASE("Sorting: mergeSorted matches std::sort on random data") {
    Rng rng(99);
    std::vector<int> data;
    for (int i = 0; i < 2000; ++i) data.push_back(static_cast<int>(rng.uniform(100)));  // many duplicates
    std::vector<int> expected = data;
    std::sort(expected.begin(), expected.end());
    CHECK(mergeSorted(data, [](int a, int b) { return a < b; }) == expected);
}

TEST_CASE("Sorting: empty, single and already sorted inputs") {
    auto less = [](int a, int b) { return a < b; };
    CHECK(mergeSorted(std::vector<int>{}, less).empty());
    CHECK(mergeSorted(std::vector<int>{7}, less) == std::vector<int>{7});
    CHECK(mergeSorted(std::vector<int>{1, 2, 3, 4}, less) == (std::vector<int>{1, 2, 3, 4}));
    CHECK(mergeSorted(std::vector<int>{4, 3, 2, 1}, less) == (std::vector<int>{1, 2, 3, 4}));
}

TEST_CASE("Sorting: descending comparator") {
    CHECK(mergeSorted(std::vector<int>{2, 9, 4}, [](int a, int b) { return a > b; }) == (std::vector<int>{9, 4, 2}));
}

TEST_CASE("Sorting: merge sort is stable (equal keys keep their original order)") {
    Rng rng(5);
    std::vector<std::pair<int, int>> items;  // (key, original index)
    for (int i = 0; i < 500; ++i) items.emplace_back(static_cast<int>(rng.uniform(10)), i);
    auto byKey = [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; };
    std::vector<std::pair<int, int>> expected = items;
    std::stable_sort(expected.begin(), expected.end(), byKey);
    CHECK(mergeSorted(items, byKey) == expected);
}

TEST_CASE("Sorting: median of odd, even, unsorted and empty lists") {
    CHECK(median({}) == 0.0);
    CHECK(median({5.0}) == 5.0);
    CHECK(median({3.0, 1.0, 2.0}) == 2.0);
    CHECK(median({4.0, 1.0, 3.0, 2.0}) == 2.5);
    CHECK(median({10.0, 1.0, 1000.0}) == 10.0);   // outlier does not drag the median
}