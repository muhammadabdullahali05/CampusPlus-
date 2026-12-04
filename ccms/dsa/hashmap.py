"""Hash map with separate chaining, written from scratch.

Each bucket is a singly linked chain of nodes. A polynomial rolling hash
is used for strings so the behaviour is the same on every run (Python's
built-in hash() of str is randomised per process). The table doubles
when the load factor passes 0.75, so put/get/remove stay O(1) on average.
"""


class _Node:
    __slots__ = ("key", "value", "next")

    def __init__(self, key, value, nxt=None):
        self.key = key
        self.value = value
        self.next = nxt


MASK64 = (1 << 64) - 1


def _mix(h):
    """Bit mixer (splitmix64 finaliser) so similar keys such as CC-1041 and
    CC-1042 land in far-apart buckets instead of neighbouring ones."""
    h &= MASK64
    h ^= h >> 30
    h = (h * 0xBF58476D1CE4E5B9) & MASK64
    h ^= h >> 27
    h = (h * 0x94D049BB133111EB) & MASK64
    return h ^ (h >> 31)


def poly_hash(key):
    """Deterministic polynomial hash h = h * 31 + ord(ch) (mod 2^61 - 1), then mixed."""
    if isinstance(key, int):
        return _mix(key)
    if isinstance(key, tuple):
        h = 7
        for part in key:
            h = (h * 1_000_003 + poly_hash(part)) % 2305843009213693951
        return _mix(h)
    h = 0
    for ch in str(key):
        h = (h * 31 + ord(ch)) % 2305843009213693951
    return _mix(h)


class HashMap:
    MAX_LOAD = 0.75

    def __init__(self, capacity=16):
        self._cap = max(4, capacity)
        self._buckets = [None] * self._cap
        self._size = 0
        self.resizes = 0

    # --- core operations -------------------------------------------------
    def _index(self, key):
        return poly_hash(key) % self._cap

    def put(self, key, value):
        i = self._index(key)
        node = self._buckets[i]
        while node:
            if node.key == key:
                node.value = value
                return
            node = node.next
        self._buckets[i] = _Node(key, value, self._buckets[i])
        self._size += 1
        if self._size / self._cap > self.MAX_LOAD:
            self._resize(self._cap * 2)

    def get(self, key, default=None):
        node = self._buckets[self._index(key)]
        while node:
            if node.key == key:
                return node.value
            node = node.next
        return default

    def contains(self, key):
        node = self._buckets[self._index(key)]
        while node:
            if node.key == key:
                return True
            node = node.next
        return False

    def remove(self, key):
        i = self._index(key)
        prev, node = None, self._buckets[i]
        while node:
            if node.key == key:
                if prev:
                    prev.next = node.next
                else:
                    self._buckets[i] = node.next
                self._size -= 1
                return node.value
            prev, node = node, node.next
        return None

    def _resize(self, new_cap):
        old = self._buckets
        self._cap = new_cap
        self._buckets = [None] * new_cap
        for head in old:
            node = head
            while node:
                i = self._index(node.key)
                self._buckets[i] = _Node(node.key, node.value, self._buckets[i])
                node = node.next
        self.resizes += 1

    # --- helpers ---------------------------------------------------------
    def __len__(self):
        return self._size

    def __contains__(self, key):
        return self.contains(key)

    def items(self):
        for head in self._buckets:
            node = head
            while node:
                yield node.key, node.value
                node = node.next

    def keys(self):
        for k, _ in self.items():
            yield k

    def values(self):
        for _, v in self.items():
            yield v

    @property
    def capacity(self):
        return self._cap

    @property
    def load_factor(self):
        return self._size / self._cap

    def probe(self, key):
        """Explain a lookup step by step (used by the DSA Lab page)."""
        h = poly_hash(key)
        i = h % self._cap
        chain, found, node = [], False, self._buckets[i]
        while node:
            chain.append(str(node.key))
            if node.key == key:
                found = True
                break
            node = node.next
        return {"key": str(key), "hash": h, "capacity": self._cap, "bucket": i,
                "chain": chain, "comparisons": len(chain), "found": found}

    def bucket_lengths(self):
        out = []
        for head in self._buckets:
            n, node = 0, head
            while node:
                n += 1
                node = node.next
            out.append(n)
        return out

    def bucket_keys(self, i):
        keys, node = [], self._buckets[i]
        while node:
            keys.append(str(node.key))
            node = node.next
        return keys
