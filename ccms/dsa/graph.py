"""Weighted undirected graph (adjacency list) with Dijkstra's algorithm."""
from .hashmap import HashMap
from .heap import MinHeap


class Graph:
    def __init__(self):
        self._adj = HashMap()   # node -> list of (neighbour, weight)
        self._nodes = []

    def add_node(self, node):
        if not self._adj.contains(node):
            self._adj.put(node, [])
            self._nodes.append(node)

    def add_edge(self, u, v, w):
        self.add_node(u)
        self.add_node(v)
        self._adj.get(u).append((v, w))
        self._adj.get(v).append((u, w))

    def neighbours(self, u):
        return self._adj.get(u, [])

    @property
    def nodes(self):
        return list(self._nodes)

    def edges(self):
        seen, out = HashMap(), []
        for u in self._nodes:
            for v, w in self._adj.get(u):
                key = (u, v) if u < v else (v, u)
                if not seen.contains(key):
                    seen.put(key, True)
                    out.append((key[0], key[1], w))
        return out

    def dijkstra(self, source, record=False):
        """Shortest distances from source. O((V + E) log V) with our MinHeap.

        Returns (dist, prev, steps). steps is a list of events for the
        visualiser when record=True.
        """
        dist, prev = HashMap(), HashMap()
        for n in self._nodes:
            dist.put(n, float("inf"))
        dist.put(source, 0)
        pq, done, steps = MinHeap(), HashMap(), []
        pq.push(0, source)
        while not pq.is_empty():
            d, u = pq.pop()
            if done.contains(u):
                continue
            done.put(u, True)
            if record:
                steps.append({"type": "visit", "node": u, "dist": d})
            for v, w in self.neighbours(u):
                nd = d + w
                if nd < dist.get(v):
                    dist.put(v, nd)
                    prev.put(v, u)
                    pq.push(nd, v)
                    if record:
                        steps.append({"type": "relax", "from": u, "to": v, "dist": nd})
        return dist, prev, steps

    @staticmethod
    def path_to(prev, target):
        path = [target]
        while prev.contains(path[-1]):
            path.append(prev.get(path[-1]))
        path.reverse()
        return path

    def nearest(self, source, candidates, record=False):
        """Nearest of several target nodes (e.g. team bases) from source."""
        dist, prev, steps = self.dijkstra(source, record)
        best, best_d = None, float("inf")
        for c in candidates:
            if dist.get(c, float("inf")) < best_d:
                best, best_d = c, dist.get(c)
        path = self.path_to(prev, best) if best is not None else []
        others = [{"node": c, "dist": dist.get(c)} for c in candidates]
        return {"target": best, "distance": best_d, "path": path,
                "candidates": others, "steps": steps}
