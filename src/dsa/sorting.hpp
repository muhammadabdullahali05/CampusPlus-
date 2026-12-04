// Stable merge sort and binary search, written from scratch.
#pragma once
#include <vector>

namespace dsa {

// Stable O(n log n) merge sort on a copy. `less(a, b)` is the ordering;
// equal items keep their original order.
template <class T, class Less>
std::vector<T> merge_sort(const std::vector<T>& items, Less less) {
    size_t n = items.size();
    if (n <= 1) return items;
    size_t mid = n / 2;
    std::vector<T> left = merge_sort(std::vector<T>(items.begin(), items.begin() + mid), less);
    std::vector<T> right = merge_sort(std::vector<T>(items.begin() + mid, items.end()), less);
    std::vector<T> out;
    out.reserve(n);
    size_t i = 0, j = 0;
    while (i < left.size() && j < right.size()) {
        if (!less(right[j], left[i])) out.push_back(left[i++]);   // take left when left <= right: stable
        else out.push_back(right[j++]);
    }
    while (i < left.size()) out.push_back(left[i++]);
    while (j < right.size()) out.push_back(right[j++]);
    return out;
}

// First index whose key >= target. O(log n).
template <class T, class Key, class K>
size_t lower_bound(const std::vector<T>& a, const K& target, Key key) {
    size_t lo = 0, hi = a.size();
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (key(a[mid]) < target) lo = mid + 1; else hi = mid; }
    return lo;
}
// First index whose key > target. O(log n).
template <class T, class Key, class K>
size_t upper_bound(const std::vector<T>& a, const K& target, Key key) {
    size_t lo = 0, hi = a.size();
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (!(target < key(a[mid]))) lo = mid + 1; else hi = mid; }
    return lo;
}
// All items with lo <= key <= hi, using two binary searches.
template <class T, class Key, class K>
std::vector<T> range_search(const std::vector<T>& a, const K& lo, const K& hi, Key key) {
    return std::vector<T>(a.begin() + lower_bound(a, lo, key), a.begin() + upper_bound(a, hi, key));
}

}  // namespace dsa
