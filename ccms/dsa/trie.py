"""Prefix tree (Trie) for location / category autocomplete.

Children are stored in our own HashMap. A node that ends a word keeps the
original display string(s) so search results keep their capitals.
Words are also indexed from the start of every token, so typing "lab"
finds "Engineering Labs · Lab 3".
"""
from .hashmap import HashMap
from .sorting import merge_sort


class _TrieNode:
    __slots__ = ("children", "values")

    def __init__(self):
        self.children = HashMap(4)
        self.values = None   # list of display strings ending here


class Trie:
    def __init__(self):
        self.root = _TrieNode()
        self.node_count = 1
        self.word_count = 0

    @staticmethod
    def _norm(s):
        return "".join(ch for ch in s.lower() if ch.isalnum() or ch == " ").strip()

    def _insert_key(self, key, value):
        node = self.root
        for ch in key:
            nxt = node.children.get(ch)
            if nxt is None:
                nxt = _TrieNode()
                node.children.put(ch, nxt)
                self.node_count += 1
            node = nxt
        if node.values is None:
            node.values = []
        if value not in node.values:
            node.values.append(value)

    def insert(self, display):
        """Insert the whole phrase and each suffix that starts at a word."""
        norm = self._norm(display)
        words = norm.split()
        for i in range(len(words)):
            self._insert_key(" ".join(words[i:]), display)
        self.word_count += 1

    def _find(self, prefix):
        node, path = self.root, []
        for ch in self._norm(prefix):
            node = node.children.get(ch)
            if node is None:
                return None, path
            path.append(ch)
        return node, path

    def starts_with(self, prefix, limit=8):
        node, _ = self._find(prefix)
        if node is None or not prefix.strip():
            return []
        out, seen, stack = [], HashMap(), [node]
        while stack and len(out) < limit:          # DFS using a list as a stack
            cur = stack.pop()
            if cur.values:
                for v in cur.values:
                    if not seen.contains(v):
                        seen.put(v, True)
                        out.append(v)
            kids = merge_sort(list(cur.children.items()), key=lambda kv: kv[0], reverse=True)
            for _, child in kids:
                stack.append(child)
        return out[:limit]

    def explain(self, prefix, depth=5, max_children=6, budget=36):
        """Return the walked path and a small subtree (at most `budget` nodes) for the DSA Lab view."""
        node, path = self._find(prefix)
        left = [budget]

        def sub(n, d):
            kids = merge_sort(list(n.children.items()), key=lambda kv: kv[0])
            res = []
            for ch, child in kids[:max_children]:
                if left[0] <= 0:
                    break
                left[0] -= 1
                expand = d > 0 and left[0] > 0
                kids_out = sub(child, d - 1) if expand else []
                res.append({"ch": ch, "end": bool(child.values), "children": kids_out,
                            "more": len(child.children) - len(kids_out)})
            return res
        return {"path": path, "matched": node is not None,
                "subtree": sub(node, depth) if node else [],
                "results": self.starts_with(prefix) if node else [],
                "nodes": self.node_count}
