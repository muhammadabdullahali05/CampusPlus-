"""Binary heaps written from scratch.

MaxHeap  - indexed priority queue (one per office). A position map
           (our own HashMap: id -> array index) gives O(log n) update-key
           and remove of any ticket.
MinHeap  - plain array heap of (key, value) pairs. Used for SLA deadlines
           (with lazy deletion) and inside Dijkstra.

Both heaps can record a trace of compare/swap steps so the DSA Lab page
can animate exactly what the algorithm did.
"""
from .hashmap import HashMap


class MaxHeap:
    def __init__(self):
        self._a = []              # list of [priority, item_id]
        self._pos = HashMap()     # item_id -> index in _a
        self.trace = None         # set to [] to record steps

    # --- internal helpers ----------------------------------------------
    def _log(self, *step):
        if self.trace is not None:
            self.trace.append(step)

    def _swap(self, i, j):
        a = self._a
        a[i], a[j] = a[j], a[i]
        self._pos.put(a[i][1], i)
        self._pos.put(a[j][1], j)
        self._log("swap", i, j)

    def _sift_up(self, i):
        while i > 0:
            p = (i - 1) // 2
            self._log("compare", i, p)
            if self._a[i][0] > self._a[p][0]:
                self._swap(i, p)
                i = p
            else:
                break

    def _sift_down(self, i):
        n = len(self._a)
        while True:
            largest, l, r = i, 2 * i + 1, 2 * i + 2
            if l < n:
                self._log("compare", l, largest)
                if self._a[l][0] > self._a[largest][0]:
                    largest = l
            if r < n:
                self._log("compare", r, largest)
                if self._a[r][0] > self._a[largest][0]:
                    largest = r
            if largest == i:
                return
            self._swap(i, largest)
            i = largest

    # --- public API ----------------------------------------------------
    def push(self, item_id, priority):
        if self._pos.contains(item_id):
            self.update_key(item_id, priority)
            return
        self._a.append([priority, item_id])
        self._pos.put(item_id, len(self._a) - 1)
        self._log("insert", len(self._a) - 1)
        self._sift_up(len(self._a) - 1)

    def peek(self):
        return (self._a[0][1], self._a[0][0]) if self._a else None

    def pop_max(self):
        if not self._a:
            return None
        top = self._a[0]
        last = self._a.pop()
        self._pos.remove(top[1])
        if self._a:
            self._a[0] = last
            self._pos.put(last[1], 0)
            self._log("move_last_to_root", len(self._a))
            self._sift_down(0)
        return top[1], top[0]

    def update_key(self, item_id, priority):
        i = self._pos.get(item_id)
        if i is None:
            return False
        old = self._a[i][0]
        self._a[i][0] = priority
        self._log("update", i, old, priority)
        if priority > old:
            self._sift_up(i)
        else:
            self._sift_down(i)
        return True

    def remove(self, item_id):
        i = self._pos.get(item_id)
        if i is None:
            return False
        last_i = len(self._a) - 1
        if i != last_i:
            self._swap(i, last_i)
        self._a.pop()
        self._pos.remove(item_id)
        if i < len(self._a):
            self._sift_up(i)
            self._sift_down(i)
        return True

    def build(self, pairs):
        """Bottom-up heap construction in O(n) (Floyd's method)."""
        self._a = [[p, i] for i, p in pairs]
        self._pos = HashMap(max(16, len(self._a) * 2))
        for idx, (_, item) in enumerate(self._a):
            self._pos.put(item, idx)
        for i in range(len(self._a) // 2 - 1, -1, -1):
            self._sift_down(i)

    def contains(self, item_id):
        return self._pos.contains(item_id)

    def priority_of(self, item_id):
        i = self._pos.get(item_id)
        return None if i is None else self._a[i][0]

    def ordered(self):
        """All items from highest to lowest priority, using a copy of the heap."""
        copy = MaxHeap()
        copy._a = [list(x) for x in self._a]
        copy._pos = HashMap(max(16, len(self._a) * 2))
        for idx, (_, item) in enumerate(copy._a):
            copy._pos.put(item, idx)
        out = []
        while len(copy):
            out.append(copy.pop_max())
        return out

    def array(self):
        return [(item, pr) for pr, item in self._a]

    def is_valid(self):
        a = self._a
        return all(a[(i - 1) // 2][0] >= a[i][0] for i in range(1, len(a)))

    def __len__(self):
        return len(self._a)


class MinHeap:
    def __init__(self):
        self._a = []   # list of (key, value)
        self.trace = None

    def _log(self, *step):
        if self.trace is not None:
            self.trace.append(step)

    def push(self, key, value):
        a = self._a
        a.append((key, value))
        i = len(a) - 1
        while i > 0:
            p = (i - 1) // 2
            if a[i][0] < a[p][0]:
                a[i], a[p] = a[p], a[i]
                self._log("swap", i, p)
                i = p
            else:
                break

    def peek(self):
        return self._a[0] if self._a else None

    def pop(self):
        a = self._a
        if not a:
            return None
        top = a[0]
        last = a.pop()
        if a:
            a[0] = last
            i, n = 0, len(a)
            while True:
                s, l, r = i, 2 * i + 1, 2 * i + 2
                if l < n and a[l][0] < a[s][0]:
                    s = l
                if r < n and a[r][0] < a[s][0]:
                    s = r
                if s == i:
                    break
                a[i], a[s] = a[s], a[i]
                self._log("swap", i, s)
                i = s
        return top

    def is_empty(self):
        return not self._a

    def array(self):
        return list(self._a)

    def __len__(self):
        return len(self._a)


def top_k(pairs, k):
    """Top-k largest (count, label) pairs using a min-heap of size k: O(n log k)."""
    h = MinHeap()
    for label, count in pairs:
        if len(h) < k:
            h.push(count, label)
        elif count > h.peek()[0]:
            h.pop()
            h.push(count, label)
    out = []
    while not h.is_empty():
        out.append(h.pop())
    out.reverse()
    return [(label, count) for count, label in out]
