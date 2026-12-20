#pragma once
#include <cstddef>
#include <vector>

namespace rg {

namespace detail {
template <class T, class Less>
void mergeSortRange(std::vector<T>& v, std::vector<T>& tmp, std::size_t lo, std::size_t hi, Less& less) {
    if (hi - lo < 2) return;
    const std::size_t mid = lo + (hi - lo) / 2;
    mergeSortRange(v, tmp, lo, mid, less);
    mergeSortRange(v, tmp, mid, hi, less);
    std::size_t i = lo, j = mid, k = lo;
    while (i < mid && j < hi) tmp[k++] = less(v[j], v[i]) ? v[j++] : v[i++];  // ties take the LEFT item: stable
    while (i < mid) tmp[k++] = v[i++];
    while (j < hi) tmp[k++] = v[j++];
    for (k = lo; k < hi; ++k) v[k] = tmp[k];
}
}  // namespace detail

// Merge sort: O(n log n) time, O(n) extra space, stable. Returns a sorted copy.
// `less(a, b)` is true when a must come before b.
template <class T, class Less>
std::vector<T> mergeSorted(std::vector<T> v, Less less) {
    if (v.size() < 2) return v;
    std::vector<T> tmp = v;  // scratch space (a copy, so T need not be default-constructible)
    detail::mergeSortRange(v, tmp, 0, v.size(), less);
    return v;
}

// Median of a list of numbers (0 for an empty list). Used to report stable benchmark times.
inline double median(const std::vector<double>& values) {
    if (values.empty()) return 0.0;
    const std::vector<double> sorted = mergeSorted(values, [](double a, double b) { return a < b; });
    const std::size_t n = sorted.size();
    return (n % 2 == 1) ? sorted[n / 2] : (sorted[n / 2 - 1] + sorted[n / 2]) / 2.0;
}

}  // namespace rg