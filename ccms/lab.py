"""Back-end for the DSA Lab page: exposes the live structures and step traces."""
import random
import time

from . import campus as C
from .dsa import HashMap, MaxHeap, Trie, merge_sort


def heap_view(engine, office):
    with engine.lock:
        engine.refresh_priorities(force=True)
        heap = engine.office_heaps.get(office)
        arr = heap.array()
        items = []
        for tid, pr in arr:
            t = engine.tickets.get(tid)
            items.append({"id": tid, "priority": pr, "label": C.CATEGORIES[t.category][0],
                          "where": C.BUILDINGS[t.building][0], "severity": t.severity, "reports": t.report_count})
        return {"office": office, "size": len(arr), "items": items, "valid": heap.is_valid()}


def heap_sandbox(values, op, value=None):
    """Run push/pop on a heap built from `values` and return every step."""
    values = [round(float(v), 1) for v in values][:31]
    h = MaxHeap()
    h.build([(f"n{i}", v) for i, v in enumerate(values)])
    start = [p for _, p in h.array()]
    h.trace = []
    result = None
    if op == "push":
        if len(start) >= 31:
            return {"error": "Sandbox heap is full (31 nodes)"}
        h.push(f"n{len(values)}", round(float(value), 1))
    elif op == "pop":
        result = h.pop_max()
        result = result[1] if result else None
    steps = [list(s) for s in h.trace]
    return {"start": start, "steps": steps, "final": [p for _, p in h.array()], "popped": result,
            "valid": h.is_valid()}


def dijkstra_trace(engine, building, office):
    r = engine.route(building, office, record=True)
    return {"source": building, "office": office, "target": r["target"], "distance": r["distance"],
            "path": r["path"], "candidates": r["candidates"], "steps": r["steps"]}


def hash_view(engine, key):
    with engine.lock:
        m = engine.tickets
        lengths = m.bucket_lengths()
        hist = HashMap()
        for n in lengths:
            hist.put(n, hist.get(n, 0) + 1)
        out = {"size": len(m), "capacity": m.capacity, "load": round(m.load_factor, 3), "resizes": m.resizes,
               "buckets": lengths, "histogram": merge_sort(list(hist.items()), key=lambda kv: kv[0])}
        if key:
            out["probe"] = m.probe(key.strip().upper())
            out["probe"]["chain_keys"] = m.bucket_keys(out["probe"]["bucket"])
        return out


def deadlines(engine, limit=12):
    with engine.lock:
        now = engine.now()
        arr = engine.deadline_heap.array()
        live, stale = [], 0
        for d, tid in arr:
            t = engine.tickets.get(tid)
            if t is None or not t.is_open or t.deadline != d:
                stale += 1
        top = merge_sort([(d, tid) for d, tid in arr], key=lambda x: x[0])
        for d, tid in top:
            t = engine.tickets.get(tid)
            if t is None or not t.is_open or t.deadline != d:
                continue
            live.append({"id": tid, "deadline": d, "in_hours": round((d - now) / 3600, 2), "level": t.level,
                         "severity": C.SEVERITY[t.severity], "label": C.CATEGORIES[t.category][0]})
            if len(live) >= limit:
                break
        heap_arr = [{"d": round((d - now) / 3600, 1), "id": tid} for d, tid in arr[:15]]
        return {"size": len(arr), "stale": stale, "next": live, "array": heap_arr}


def linear_view(engine, staff_id=None):
    with engine.lock:
        q = engine.notifications
        stacks = []
        for uid, st in engine.undo_stacks.items():
            row = engine.db.execute("SELECT name, office FROM users WHERE id=?", (uid,)).fetchone()
            stacks.append({"user": row["name"], "office": row["office"], "items": st.to_list()})
        return {"queue": q.to_list(), "queue_state": q.state(), "stacks": stacks}


def benchmark(sizes=(1000, 5000, 20000)):
    """Compare our structures against naive list-based versions."""
    rng = random.Random(1)
    rows = []
    for n in sizes:
        pri = [rng.random() * 100 for _ in range(n)]
        # 1) priority queue under load: n tickets waiting, then 500 rounds of
        #    "a new report arrives" + "staff take the most urgent one"
        ops = [rng.random() * 100 for _ in range(500)]
        h = MaxHeap()
        h.build(list(enumerate(pri)))
        t0 = time.perf_counter()
        for k, p in enumerate(ops):
            h.push(n + k, p)
            h.pop_max()
        heap_ms = (time.perf_counter() - t0) * 1000
        lst = list(pri)
        t0 = time.perf_counter()
        for p in ops:                             # unsorted list: append O(1), find max O(n)
            lst.append(p)
            m = 0
            for j in range(1, len(lst)):
                if lst[j] > lst[m]:
                    m = j
            lst.pop(m)
        list_ms = (time.perf_counter() - t0) * 1000
        # 2) lookup by ticket id: 2000 lookups
        keys = [f"CC-{i}" for i in range(n)]
        hm = HashMap()
        for k in keys:
            hm.put(k, True)
        probes = [keys[rng.randrange(n)] for _ in range(2000)]
        t0 = time.perf_counter()
        for k in probes:
            hm.get(k)
        hash_ms = (time.perf_counter() - t0) * 1000
        t0 = time.perf_counter()
        for k in probes[:200]:                    # linear search (200 only, scaled x10)
            for x in keys:
                if x == k:
                    break
        linear_ms = (time.perf_counter() - t0) * 1000 * 10
        # 3) autocomplete: 300 prefix queries over n place names
        words = [f"block {rng.randrange(n)} room {i}" for i in range(n)]
        tr = Trie()
        for w in words:
            tr._insert_key(w, w)
        prefixes = [w[:10] for w in rng.sample(words, 300)]
        t0 = time.perf_counter()
        for p in prefixes:
            tr.starts_with(p, 5)
        trie_ms = (time.perf_counter() - t0) * 1000
        t0 = time.perf_counter()
        for p in prefixes:                        # naive: test every name
            out = []
            for w in words:
                if w.startswith(p):
                    out.append(w)
            out[:5]
        scan_ms = (time.perf_counter() - t0) * 1000
        rows.append({"n": n, "heap": round(heap_ms, 1), "list": round(list_ms, 1), "hash": round(hash_ms, 2),
                     "linear": round(linear_ms, 1), "trie": round(trie_ms, 1), "scan": round(scan_ms, 1)})
    return rows
