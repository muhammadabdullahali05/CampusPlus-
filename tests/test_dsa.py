"""Unit tests: every hand-written structure is checked against Python's built-ins."""
import heapq
import random

from ccms.dsa import (HashMap, MaxHeap, MinHeap, top_k, Graph, Trie, Queue, Stack, DoublyLinkedList,
                      merge_sort, lower_bound, upper_bound, range_search)

rng = random.Random(42)


def test_hashmap_matches_dict():
    m, ref = HashMap(4), {}
    for _ in range(5000):
        k = f"CC-{rng.randrange(800)}"
        op = rng.random()
        if op < 0.6:
            v = rng.random()
            m.put(k, v)
            ref[k] = v
        elif op < 0.8:
            assert m.remove(k) == ref.pop(k, None)
        else:
            assert m.get(k) == ref.get(k)
    assert len(m) == len(ref)
    assert dict(m.items()) == ref
    assert m.load_factor <= 0.75
    assert m.resizes > 0


def test_hashmap_tuple_and_empty():
    m = HashMap()
    assert m.get("x") is None and m.remove("x") is None and len(m) == 0
    m.put(("labs", "Lab 3", "water_leak"), "CC-1")
    assert m.contains(("labs", "Lab 3", "water_leak"))
    assert not m.contains(("labs", "Lab 1", "water_leak"))
    assert m.probe(("labs", "Lab 3", "water_leak"))["found"]


def test_maxheap_against_heapq():
    h, ref = MaxHeap(), []
    for i in range(3000):
        p = rng.randint(0, 100)
        h.push(i, p)
        heapq.heappush(ref, (-p, i))
        if rng.random() < 0.3:
            item, pr = h.pop_max()
            assert pr == -heapq.heappop(ref)[0]
            ref = [x for x in ref]  # same multiset of priorities
    assert h.is_valid()
    out = [h.pop_max()[1] for _ in range(len(h))]
    assert out == sorted(out, reverse=True)


def test_maxheap_update_and_remove():
    h = MaxHeap()
    for i, p in enumerate([5, 9, 1, 7, 3]):
        h.push(f"t{i}", p)
    h.update_key("t2", 20)          # 1 -> 20 moves to the top
    assert h.peek() == ("t2", 20)
    h.update_key("t2", 0)           # and back down
    assert h.peek() == ("t1", 9)
    assert h.remove("t1") and not h.contains("t1")
    assert h.is_valid()
    assert [x for x, _ in h.ordered()] == ["t3", "t0", "t4", "t2"]
    assert h.pop_max() == ("t3", 7)
    assert MaxHeap().pop_max() is None


def test_maxheap_build_bottom_up():
    vals = [rng.random() for _ in range(1000)]
    h = MaxHeap()
    h.build(list(enumerate(vals)))
    assert h.is_valid() and len(h) == 1000
    assert h.pop_max()[1] == max(vals)


def test_minheap_and_topk():
    h = MinHeap()
    vals = [rng.randint(0, 1000) for _ in range(500)]
    for v in vals:
        h.push(v, str(v))
    assert [h.pop()[0] for _ in range(500)] == sorted(vals)
    assert h.pop() is None
    pairs = [(f"b{i}", rng.randint(0, 99)) for i in range(200)]
    assert [c for _, c in top_k(pairs, 5)] == sorted((c for _, c in pairs), reverse=True)[:5]


def test_dijkstra_matches_proposal_example():
    g = Graph()
    for u, v, w in [("Hostel B", "Library", 160), ("Library", "Cafeteria", 130), ("Cafeteria", "South", 140),
                    ("Hostel B", "South", 300), ("Hostel B", "Sports", 150), ("Sports", "North", 130),
                    ("Library", "Block B", 140), ("Block B", "North", 120)]:
        g.add_edge(u, v, w)
    r = g.nearest("Hostel B", ["North", "South"])
    assert r["target"] == "North" and r["distance"] == 280
    assert r["path"] == ["Hostel B", "Sports", "North"]


def test_dijkstra_random_against_bellman_ford():
    g, nodes = Graph(), [f"n{i}" for i in range(40)]
    edges = []
    for _ in range(120):
        u, v, w = rng.choice(nodes), rng.choice(nodes), rng.randint(1, 50)
        if u != v:
            g.add_edge(u, v, w)
            edges.append((u, v, w))
    dist, _, _ = g.dijkstra("n0")
    ref = {n: float("inf") for n in g.nodes}
    ref["n0"] = 0
    for _ in range(len(ref)):
        for u, v, w in edges:
            ref[v] = min(ref[v], ref[u] + w)
            ref[u] = min(ref[u], ref[v] + w)
    assert all(dist.get(n) == ref[n] for n in g.nodes)


def test_trie():
    t = Trie()
    for s in ["Hostel A · Room 110", "Hostel B · Mess", "Engineering Labs · Lab 3", "Library · Reading Hall"]:
        t.insert(s)
    assert set(t.starts_with("hos")) == {"Hostel A · Room 110", "Hostel B · Mess"}
    assert t.starts_with("lab") == ["Engineering Labs · Lab 3"]     # matches the start of any word
    assert t.starts_with("xyz") == [] and t.starts_with("") == []
    assert t.explain("hos")["matched"]


def test_queue_stack_list():
    q = Queue(2)
    for i in range(10):
        q.enqueue(i)
    assert [q.dequeue() for _ in range(4)] == [0, 1, 2, 3]
    for i in range(10, 20):
        q.enqueue(i)
    assert q.to_list() == list(range(4, 20)) and len(q) == 16
    s = Stack(limit=3)
    for i in range(5):
        s.push(i)
    assert s.pop() == 4 and s.to_list() == [3, 2] and len(s) == 2
    ll = DoublyLinkedList()
    for i in range(5):
        ll.append(i)
    assert list(ll) == [0, 1, 2, 3, 4] and list(ll.reversed()) == [4, 3, 2, 1, 0]


def test_merge_sort_and_binary_search():
    data = [(rng.randint(0, 20), i) for i in range(2000)]
    assert merge_sort(data, key=lambda x: x[0]) == sorted(data, key=lambda x: x[0])   # stable
    assert merge_sort(data, key=lambda x: x[0], reverse=True) == sorted(data, key=lambda x: -x[0])
    xs = sorted(rng.randint(0, 100) for _ in range(500))
    import bisect
    for t in range(-1, 102):
        assert lower_bound(xs, t) == bisect.bisect_left(xs, t)
        assert upper_bound(xs, t) == bisect.bisect_right(xs, t)
    assert range_search(xs, 10, 20) == [x for x in xs if 10 <= x <= 20]
