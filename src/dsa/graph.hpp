// Weighted undirected graph (adjacency list) with Dijkstra's algorithm.
#pragma once
#include <limits>
#include <string>
#include <vector>

#include "hashmap.hpp"
#include "heap.hpp"

namespace dsa {

struct DijkstraStep { std::string type, node, from, to; double dist; };   // type: "visit" or "relax"

struct DijkstraResult {
    HashMap<std::string, double> dist;
    HashMap<std::string, std::string> prev;
    std::vector<DijkstraStep> steps;
};

struct Edge { std::string u, v; int w; };

class Graph {
    HashMap<std::string, std::vector<std::pair<std::string, int>>> adj_;
    std::vector<std::string> nodes_;
public:
    static constexpr double INF = std::numeric_limits<double>::infinity();

    void add_node(const std::string& n) {
        if (!adj_.contains(n)) { adj_.put(n, {}); nodes_.push_back(n); }
    }
    void add_edge(const std::string& u, const std::string& v, int w) {
        add_node(u); add_node(v);
        adj_.find(u)->push_back({v, w});
        adj_.find(v)->push_back({u, w});
    }
    const std::vector<std::string>& nodes() const { return nodes_; }
    std::vector<std::pair<std::string, int>> neighbours(const std::string& u) const { return adj_.get(u); }

    std::vector<Edge> edges() const {
        HashMap<std::pair<std::string, std::string>, bool> seen;
        std::vector<Edge> out;
        for (auto& u : nodes_)
            for (auto& [v, w] : *adj_.find(u)) {
                auto key = u < v ? std::make_pair(u, v) : std::make_pair(v, u);
                if (!seen.contains(key)) { seen.put(key, true); out.push_back({key.first, key.second, w}); }
            }
        return out;
    }

    // Shortest distances from source. O((V + E) log V) with our MinHeap.
    DijkstraResult dijkstra(const std::string& source, bool record = false) const {
        DijkstraResult r;
        for (auto& n : nodes_) r.dist.put(n, INF);
        r.dist.put(source, 0);
        MinHeap<double, std::string> pq;
        HashMap<std::string, bool> done;
        pq.push(0, source);
        while (!pq.empty()) {
            auto [d, u] = pq.pop();
            if (done.contains(u)) continue;                 // stale entry: already settled
            done.put(u, true);
            if (record) r.steps.push_back({"visit", u, "", "", d});
            for (auto& [v, w] : neighbours(u)) {
                double nd = d + w;
                if (nd < r.dist.get(v, INF)) {
                    r.dist.put(v, nd);
                    r.prev.put(v, u);
                    pq.push(nd, v);
                    if (record) r.steps.push_back({"relax", "", u, v, nd});
                }
            }
        }
        return r;
    }

    static std::vector<std::string> path_to(const HashMap<std::string, std::string>& prev, const std::string& target) {
        std::vector<std::string> path{target};
        while (prev.contains(path.back())) path.push_back(prev.get(path.back()));
        return std::vector<std::string>(path.rbegin(), path.rend());
    }

    struct Nearest {
        std::string target; double distance = INF;
        std::vector<std::string> path;
        std::vector<std::pair<std::string, double>> candidates;
        std::vector<DijkstraStep> steps;
    };
    // Nearest of several target nodes (e.g. team bases) from source.
    Nearest nearest(const std::string& source, const std::vector<std::string>& candidates, bool record = false) const {
        DijkstraResult r = dijkstra(source, record);
        Nearest out;
        for (auto& c : candidates) {
            double d = r.dist.get(c, INF);
            out.candidates.push_back({c, d});
            if (d < out.distance) { out.distance = d; out.target = c; }
        }
        if (!out.target.empty()) out.path = path_to(r.prev, out.target);
        out.steps = std::move(r.steps);
        return out;
    }
};

}  // namespace dsa
