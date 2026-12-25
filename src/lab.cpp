#include "lab.hpp"

#include <chrono>
#include <cmath>
#include <random>

using std::string;

namespace {
double ms_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
json steps_json(const std::vector<dsa::HeapStep>& steps) {
    json out = json::array();
    for (auto& s : steps) {
        json row = json::array({s.type});
        double v[3] = {s.a, s.b, s.c};
        for (int i = 0; i < s.n; ++i) {
            if (s.type == "update" && i > 0) row.push_back(v[i]);      // old / new priority stay decimals
            else row.push_back((long long)v[i]);
        }
        out.push_back(row);
    }
    return out;
}
json trie_views(const std::vector<dsa::Trie::View>& v) {
    json a = json::array();
    for (auto& n : v) a.push_back({{"ch", string(1, n.ch)}, {"end", n.end}, {"children", trie_views(n.children)}, {"more", n.more}});
    return a;
}
}  // namespace

namespace lab {

json heap_view(Engine& e, const string& office) {
    std::lock_guard<std::recursive_mutex> g(e.mtx);
    e.refresh_priorities(true);
    const dsa::MaxHeap* heap = e.office_heaps.find(office);
    json items = json::array();
    for (auto& [tid, pr] : heap->array()) {
        TicketPtr t = e.tickets.get(tid);
        items.push_back({{"id", tid}, {"priority", pr}, {"label", campus::category(t->category)->label},
                         {"where", campus::building(t->building)->name}, {"severity", t->severity}, {"reports", t->report_count}});
    }
    return {{"office", office}, {"size", heap->size()}, {"items", items}, {"valid", heap->is_valid()}};
}

// Run push / popMax on a heap built from `values` and return every step.
json heap_sandbox(const json& values, const string& op, double value) {
    std::vector<std::pair<string, double>> pairs;
    for (size_t i = 0; i < values.size() && i < 31; ++i) pairs.push_back({"n" + std::to_string(i), round_to(values[i].get<double>(), 1)});
    dsa::MaxHeap h;
    h.build(pairs);
    json start = json::array();
    for (auto& [id, p] : h.array()) start.push_back(p);
    std::vector<dsa::HeapStep> trace;
    h.trace = &trace;
    json popped;
    if (op == "push") {
        if (start.size() >= 31) return {{"error", "The sandbox heap is full (31 nodes)."}};
        h.push("n" + std::to_string(pairs.size()), round_to(value, 1));
    } else if (op == "pop") {
        string id; double pr;
        if (h.pop_max(id, pr)) popped = pr;
    }
    h.trace = nullptr;
    json fin = json::array();
    for (auto& [id, p] : h.array()) fin.push_back(p);
    return {{"start", start}, {"steps", steps_json(trace)}, {"final", fin}, {"popped", popped}, {"valid", h.is_valid()}};
}

json dijkstra_trace(Engine& e, const string& building, const string& office) {
    auto r = e.route(building, office, true);
    json cands = json::array(), steps = json::array();
    for (auto& [c, d] : r.candidates) cands.push_back({{"node", c}, {"dist", d}});
    for (auto& s : r.steps) {
        if (s.type == "visit") steps.push_back({{"type", "visit"}, {"node", s.node}, {"dist", s.dist}});
        else steps.push_back({{"type", "relax"}, {"from", s.from}, {"to", s.to}, {"dist", s.dist}});
    }
    return {{"source", building}, {"office", office}, {"target", r.target}, {"distance", r.distance},
            {"path", r.path}, {"candidates", cands}, {"steps", steps}};
}

json hash_view(Engine& e, const string& key) {
    std::lock_guard<std::recursive_mutex> g(e.mtx);
    auto& m = e.tickets;
    auto lengths = m.bucket_lengths();
    dsa::HashMap<int, int> hist;
    for (int n : lengths) hist.put(n, hist.get(n, 0) + 1);
    auto hs = dsa::merge_sort(hist.items(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; });
    json histogram = json::array();
    for (auto& [k, v] : hs) histogram.push_back({k, v});
    json out = {{"size", m.size()}, {"capacity", m.capacity()}, {"load", round_to(m.load_factor(), 3)},
                {"resizes", m.resizes}, {"buckets", lengths}, {"histogram", histogram}};
    string k = key;
    while (!k.empty() && k.back() == ' ') k.pop_back();
    while (!k.empty() && k.front() == ' ') k.erase(0, 1);
    for (auto& c : k) c = (char)std::toupper((unsigned char)c);
    if (!k.empty()) {
        auto ident = [](const string& s) { return s; };
        auto p = m.probe(k, ident);
        out["probe"] = {{"key", p.key}, {"hash", p.hash}, {"capacity", p.capacity}, {"bucket", p.bucket}, {"chain", p.chain},
                        {"comparisons", p.chain.size()}, {"found", p.found}, {"chain_keys", m.bucket_keys(p.bucket, ident)}};
    }
    return out;
}

json deadlines(Engine& e, size_t limit) {
    std::lock_guard<std::recursive_mutex> g(e.mtx);
    double now = e.now();
    const auto& arr = e.deadline_heap.array();
    auto live_entry = [&](double d, const string& tid) {
        const TicketPtr* t = e.tickets.find(tid);
        return t && (*t)->is_open() && (*t)->deadline == d;
    };
    int stale = 0;
    for (auto& [d, tid] : arr) if (!live_entry(d, tid)) ++stale;
    auto sorted = dsa::merge_sort(arr, [](const std::pair<double, string>& a, const std::pair<double, string>& b) { return a.first < b.first; });
    json live = json::array();
    for (auto& [d, tid] : sorted) {
        if (!live_entry(d, tid)) continue;
        TicketPtr t = e.tickets.get(tid);
        live.push_back({{"id", tid}, {"deadline", d}, {"in_hours", round_to((d - now) / 3600, 2)}, {"level", t->level},
                        {"severity", campus::severity_label(t->severity)}, {"label", campus::category(t->category)->label}});
        if (live.size() >= limit) break;
    }
    json heap_arr = json::array();
    for (size_t i = 0; i < arr.size() && i < 15; ++i) heap_arr.push_back({{"d", round_to((arr[i].first - now) / 3600, 1)}, {"id", arr[i].second}});
    return {{"size", arr.size()}, {"stale", stale}, {"next", live}, {"array", heap_arr}};
}

json linear_view(Engine& e) {
    std::lock_guard<std::recursive_mutex> g(e.mtx);
    json stacks = json::array();
    e.undo_stacks.for_each([&](const long long& uid, const dsa::Stack<json>& st) {
        json row = e.db.one("SELECT name, office FROM users WHERE id=?", {uid});
        stacks.push_back({{"user", row["name"]}, {"office", row["office"]}, {"items", st.to_list()}});
    });
    const auto& q = e.notifications;
    return {{"queue", q.to_list()},
            {"queue_state", {{"capacity", q.capacity()}, {"head", q.head()}, {"tail", q.tail()}, {"size", q.size()}}},
            {"stacks", stacks}};
}

json trie_view(Engine& e, const string& prefix, int depth) {
    auto x = e.trie.explain(prefix, depth);
    json path = json::array();
    for (char c : x.path) path.push_back(string(1, c));
    return {{"path", path}, {"matched", x.matched}, {"subtree", trie_views(x.subtree)}, {"results", x.results}, {"nodes", x.nodes}};
}

json benchmark() {
    std::mt19937 rng(1);
    std::uniform_real_distribution<double> U(0, 100);
    json rows = json::array();
    for (int n : {1000, 5000, 20000}) {
        std::vector<double> pri(n);
        for (auto& p : pri) p = U(rng);
        // 1) priority queue under load: n tickets waiting, then 500 rounds of
        //    "a new report arrives" + "staff take the most urgent one"
        std::vector<double> ops(500);
        for (auto& p : ops) p = U(rng);
        dsa::MaxHeap h;
        std::vector<std::pair<string, double>> pairs;
        for (int i = 0; i < n; ++i) pairs.push_back({std::to_string(i), pri[i]});
        h.build(pairs);
        auto t0 = std::chrono::steady_clock::now();
        string id; double pr;
        for (size_t k = 0; k < ops.size(); ++k) { h.push(std::to_string(n + k), ops[k]); h.pop_max(id, pr); }
        double heap_ms = ms_since(t0);
        std::vector<double> lst = pri;
        t0 = std::chrono::steady_clock::now();
        for (double p : ops) {                               // unsorted list: append O(1), find max O(n)
            lst.push_back(p);
            size_t m = 0;
            for (size_t j = 1; j < lst.size(); ++j) if (lst[j] > lst[m]) m = j;
            lst.erase(lst.begin() + m);
        }
        double list_ms = ms_since(t0);
        // 2) lookup by ticket id: 20,000 lookups (hash) vs 2,000 linear scans (x10)
        std::vector<string> keys;
        for (int i = 0; i < n; ++i) keys.push_back("CP-" + std::to_string(i));
        dsa::HashMap<string, bool> hm;
        for (auto& k : keys) hm.put(k, true);
        std::vector<string> probes;
        for (int i = 0; i < 20000; ++i) probes.push_back(keys[rng() % n]);
        volatile int hits = 0;
        t0 = std::chrono::steady_clock::now();
        for (auto& k : probes) hits += hm.contains(k);
        double hash_ms = ms_since(t0) / 10;                  // per 2,000 lookups
        t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 2000; ++i) for (auto& x : keys) if (x == probes[i]) { hits += 1; break; }
        double linear_ms = ms_since(t0);
        // 3) autocomplete: 300 prefix queries over n place names
        std::vector<string> words;
        for (int i = 0; i < n; ++i) words.push_back("block " + std::to_string(rng() % n) + " room " + std::to_string(i));
        dsa::Trie tr;
        for (auto& w : words) tr.insert_whole(w);
        std::vector<string> prefixes;
        for (int i = 0; i < 300; ++i) prefixes.push_back(words[rng() % n].substr(0, 10));
        t0 = std::chrono::steady_clock::now();
        for (auto& p : prefixes) hits += (int)tr.starts_with(p, 5).size();
        double trie_ms = ms_since(t0);
        t0 = std::chrono::steady_clock::now();
        for (auto& p : prefixes) {                           // naive: test every name
            std::vector<string> out;
            for (auto& w : words) if (w.compare(0, p.size(), p) == 0) out.push_back(w);
            hits += (int)out.size();
        }
        double scan_ms = ms_since(t0);
        auto r2 = [](double x) { return round_to(x, 2); };
        rows.push_back({{"n", n}, {"heap", r2(heap_ms)}, {"list", r2(list_ms)}, {"hash", r2(hash_ms)},
                        {"linear", r2(linear_ms)}, {"trie", r2(trie_ms)}, {"scan", r2(scan_ms)}});
    }
    return rows;
}

}  // namespace lab
