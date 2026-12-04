"""Stable merge sort and binary search, written from scratch."""


def merge_sort(items, key=lambda x: x, reverse=False):
    """Stable O(n log n) merge sort. Returns a new list."""
    n = len(items)
    if n <= 1:
        return list(items)
    mid = n // 2
    left = merge_sort(items[:mid], key, reverse)
    right = merge_sort(items[mid:], key, reverse)
    out, i, j = [], 0, 0
    while i < len(left) and j < len(right):
        a, b = key(left[i]), key(right[j])
        # "<=" (or ">=") keeps equal items in their original order: stable
        take_left = (a >= b) if reverse else (a <= b)
        if take_left:
            out.append(left[i])
            i += 1
        else:
            out.append(right[j])
            j += 1
    out.extend(left[i:])
    out.extend(right[j:])
    return out


def lower_bound(sorted_items, target, key=lambda x: x):
    """First index whose key >= target. O(log n)."""
    lo, hi = 0, len(sorted_items)
    while lo < hi:
        mid = (lo + hi) // 2
        if key(sorted_items[mid]) < target:
            lo = mid + 1
        else:
            hi = mid
    return lo


def upper_bound(sorted_items, target, key=lambda x: x):
    """First index whose key > target. O(log n)."""
    lo, hi = 0, len(sorted_items)
    while lo < hi:
        mid = (lo + hi) // 2
        if key(sorted_items[mid]) <= target:
            lo = mid + 1
        else:
            hi = mid
    return lo


def range_search(sorted_items, lo_key, hi_key, key=lambda x: x):
    """All items with lo_key <= key <= hi_key, using two binary searches."""
    return sorted_items[lower_bound(sorted_items, lo_key, key):upper_bound(sorted_items, hi_key, key)]
