// Unit tests: every hand-written structure is checked against the C++ standard library.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <queue>
#include <random>

#include "dsa/graph.hpp"
#include "dsa/hashmap.hpp"
#include "dsa/heap.hpp"
#include "dsa/linear.hpp"
#include "dsa/sorting.hpp"
#include "dsa/trie.hpp"

using namespace dsa;
using std::string;

static std::mt19937 rng(42);
static int rnd(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }
static double unif() { return std::uniform_real_distribution<double>(0, 1)(rng); }

TEST(HashMap, MatchesStdMap) {
    HashMap<string, double> m(4);
    std::map<string, double> ref;
    for (int i = 0; i < 5000; ++i) {
        string k = "CP-" + std::to_string(rnd(0, 799));
        double op = unif();
        if (op < 0.6) { double v = unif(); m.put(k, v); ref[k] = v; }
        else if (op < 0.8) EXPECT_EQ(m.remove(k), ref.erase(k) == 1);
        else { auto it = ref.find(k); EXPECT_EQ(m.contains(k), it != ref.end()); if (it != ref.end()) { EXPECT_EQ(m.get(k), it->second); } }
    }
    EXPECT_EQ(m.size(), ref.size());
    for (auto& [k, v] : m.items()) EXPECT_EQ(ref.at(k), v);
    EXPECT_LE(m.load_factor(), 0.75);
    EXPECT_GT(m.resizes, 0);
}

TEST(HashMap, TupleKeysAndEmpty) {
    HashMap<string, string> e;
    EXPECT_FALSE(e.contains("x"));
    EXPECT_FALSE(e.remove("x"));
    EXPECT_EQ(e.size(), 0u);
    HashMap<std::pair<string, string>, string> m;
    m.put({"labs", "Lab 3"}, "CP-1");
    EXPECT_TRUE(m.contains({"labs", "Lab 3"}));
    EXPECT_FALSE(m.contains({"labs", "Lab 1"}));
}

TEST(MaxHeap, AgainstPriorityQueue) {
    MaxHeap h;
    std::priority_queue<double> ref;
    for (int i = 0; i < 3000; ++i) {
        double p = rnd(0, 100);
        h.push("t" + std::to_string(i), p);
        ref.push(p);
        if (unif() < 0.3) {
            string id; double pr;
            ASSERT_TRUE(h.pop_max(id, pr));
            EXPECT_EQ(pr, ref.top());
            ref.pop();
        }
    }
    EXPECT_TRUE(h.is_valid());
    EXPECT_EQ(h.size(), ref.size());
    string id; double pr, last = 1e9;
    while (h.pop_max(id, pr)) { EXPECT_LE(pr, last); last = pr; }
}

TEST(MaxHeap, UpdateKeyAndRemove) {
    MaxHeap h;
    double ps[] = {5, 9, 1, 7, 3};
    for (int i = 0; i < 5; ++i) h.push("t" + std::to_string(i), ps[i]);
    string id; double pr;
    h.update_key("t2", 20);                       // 1 -> 20 moves to the top
    h.peek(id, pr); EXPECT_EQ(id, "t2"); EXPECT_EQ(pr, 20);
    h.update_key("t2", 0);                        // and back down
    h.peek(id, pr); EXPECT_EQ(id, "t1"); EXPECT_EQ(pr, 9);
    EXPECT_TRUE(h.remove("t1"));
    EXPECT_FALSE(h.contains("t1"));
    EXPECT_TRUE(h.is_valid());
    std::vector<string> order;
    for (auto& [k, v] : h.ordered()) order.push_back(k);
    EXPECT_EQ(order, (std::vector<string>{"t3", "t0", "t4", "t2"}));
    MaxHeap empty;
    EXPECT_FALSE(empty.pop_max(id, pr));
}

TEST(MaxHeap, BuildBottomUp) {
    std::vector<std::pair<string, double>> pairs;
    double mx = -1;
    for (int i = 0; i < 1000; ++i) { double v = unif(); pairs.push_back({std::to_string(i), v}); mx = std::max(mx, v); }
    MaxHeap h;
    h.build(pairs);
    EXPECT_TRUE(h.is_valid());
    EXPECT_EQ(h.size(), 1000u);
    string id; double pr;
    h.pop_max(id, pr);
    EXPECT_EQ(pr, mx);
}

TEST(MinHeap, SortsAndTopK) {
    MinHeap<int, string> h;
    std::vector<int> vals;
    for (int i = 0; i < 500; ++i) { vals.push_back(rnd(0, 1000)); h.push(vals.back(), std::to_string(vals.back())); }
    std::sort(vals.begin(), vals.end());
    std::vector<int> out;
    while (!h.empty()) out.push_back(h.pop().first);
    EXPECT_EQ(out, vals);
    std::vector<std::pair<string, int>> pairs;
    std::vector<int> counts;
    for (int i = 0; i < 200; ++i) { pairs.push_back({"b" + std::to_string(i), rnd(0, 99)}); counts.push_back(pairs.back().second); }
    std::sort(counts.rbegin(), counts.rend());
    auto top = top_k(pairs, 5);
    ASSERT_EQ(top.size(), 5u);
    for (int i = 0; i < 5; ++i) EXPECT_EQ(top[i].second, counts[i]);
}

TEST(Graph, DijkstraProposalExample) {
    Graph g;
    g.add_edge("Hostel B", "Library", 160); g.add_edge("Library", "Cafeteria", 130);
    g.add_edge("Cafeteria", "South", 140);  g.add_edge("Hostel B", "South", 300);
    g.add_edge("Hostel B", "Sports", 150);  g.add_edge("Sports", "North", 130);
    g.add_edge("Library", "Block B", 140);  g.add_edge("Block B", "North", 120);
    auto r = g.nearest("Hostel B", {"North", "South"});
    EXPECT_EQ(r.target, "North");
    EXPECT_EQ(r.distance, 280);
    EXPECT_EQ(r.path, (std::vector<string>{"Hostel B", "Sports", "North"}));
}

TEST(Graph, DijkstraAgainstBellmanFord) {
    Graph g;
    std::vector<std::tuple<string, string, int>> edges;
    for (int i = 0; i < 120; ++i) {
        string u = "n" + std::to_string(rnd(0, 39)), v = "n" + std::to_string(rnd(0, 39));
        int w = rnd(1, 50);
        if (u != v) { g.add_edge(u, v, w); edges.push_back({u, v, w}); }
    }
    g.add_node("n0");
    auto r = g.dijkstra("n0");
    std::map<string, double> ref;
    for (auto& n : g.nodes()) ref[n] = Graph::INF;
    ref["n0"] = 0;
    for (size_t k = 0; k < ref.size(); ++k)
        for (auto& [u, v, w] : edges) { ref[v] = std::min(ref[v], ref[u] + w); ref[u] = std::min(ref[u], ref[v] + w); }
    for (auto& n : g.nodes()) EXPECT_EQ(r.dist.get(n, Graph::INF), ref[n]) << n;
}

TEST(Trie, PrefixSearch) {
    Trie t;
    for (auto s : {"Hostel A · Room 110", "Hostel B · Mess", "Engineering Labs · Lab 3", "Library · Reading Hall"}) t.insert(s);
    auto hos = t.starts_with("hos");
    std::sort(hos.begin(), hos.end());
    EXPECT_EQ(hos, (std::vector<string>{"Hostel A · Room 110", "Hostel B · Mess"}));
    EXPECT_EQ(t.starts_with("lab"), (std::vector<string>{"Engineering Labs · Lab 3"}));   // start of any word
    EXPECT_TRUE(t.starts_with("xyz").empty());
    EXPECT_TRUE(t.starts_with("").empty());
    EXPECT_TRUE(t.explain("hos").matched);
}

TEST(Linear, QueueStackList) {
    Queue<int> q(2);
    for (int i = 0; i < 10; ++i) q.enqueue(i);
    int x;
    for (int i = 0; i < 4; ++i) { ASSERT_TRUE(q.dequeue(x)); EXPECT_EQ(x, i); }
    for (int i = 10; i < 20; ++i) q.enqueue(i);
    std::vector<int> want;
    for (int i = 4; i < 20; ++i) want.push_back(i);
    EXPECT_EQ(q.to_list(), want);
    EXPECT_EQ(q.size(), 16u);

    Stack<int> s(3);
    for (int i = 0; i < 5; ++i) s.push(i);
    ASSERT_TRUE(s.pop(x));
    EXPECT_EQ(x, 4);
    EXPECT_EQ(s.to_list(), (std::vector<int>{3, 2}));

    DoublyLinkedList<int> ll;
    for (int i = 0; i < 5; ++i) ll.append(i);
    EXPECT_EQ(ll.to_vector(), (std::vector<int>{0, 1, 2, 3, 4}));
    EXPECT_EQ(ll.reversed(), (std::vector<int>{4, 3, 2, 1, 0}));
}

TEST(Sorting, MergeSortAndBinarySearch) {
    std::vector<std::pair<int, int>> data;
    for (int i = 0; i < 2000; ++i) data.push_back({rnd(0, 20), i});
    auto ref = data;
    std::stable_sort(ref.begin(), ref.end(), [](auto& a, auto& b) { return a.first < b.first; });
    EXPECT_EQ(merge_sort(data, [](auto& a, auto& b) { return a.first < b.first; }), ref);   // stable

    std::vector<int> xs;
    for (int i = 0; i < 500; ++i) xs.push_back(rnd(0, 100));
    std::sort(xs.begin(), xs.end());
    auto id = [](int v) { return v; };
    for (int t = -1; t < 102; ++t) {
        EXPECT_EQ(lower_bound(xs, t, id), (size_t)(std::lower_bound(xs.begin(), xs.end(), t) - xs.begin()));
        EXPECT_EQ(upper_bound(xs, t, id), (size_t)(std::upper_bound(xs.begin(), xs.end(), t) - xs.begin()));
    }
    std::vector<int> want;
    for (int v : xs) if (v >= 10 && v <= 20) want.push_back(v);
    EXPECT_EQ(range_search(xs, 10, 20, id), want);
}
