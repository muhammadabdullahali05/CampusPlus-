// Binary heaps written from scratch.
//
// MaxHeap - indexed priority queue (one per office). A position map (our own
//           HashMap: id -> array index) gives O(log n) update-key and remove.
// MinHeap - plain array heap of (key, value) pairs. Used for SLA deadlines
//           (with lazy deletion), inside Dijkstra and for top-k.
//
// Both can record a trace of compare / swap steps so the DSA Lab page can
// animate exactly what the algorithm did.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "hashmap.hpp"

namespace dsa {

struct HeapStep {            // one recorded operation: type + up to 3 numbers
    std::string type;
    double a = 0, b = 0, c = 0;
    int n = 0;               // how many numbers are meaningful
};

class MaxHeap {
    std::vector<std::pair<double, std::string>> a_;   // (priority, item id)
    HashMap<std::string, int> pos_;                   // item id -> index in a_

    void log(const char* t, int n = 0, double x = 0, double y = 0, double z = 0) {
        if (trace) trace->push_back({t, x, y, z, n});
    }
    void swap_at(int i, int j) {
        std::swap(a_[i], a_[j]);
        pos_.put(a_[i].second, i);
        pos_.put(a_[j].second, j);
        log("swap", 2, i, j);
    }
    void sift_up(int i) {
        while (i > 0) {
            int p = (i - 1) / 2;
            log("compare", 2, i, p);
            if (a_[i].first > a_[p].first) { swap_at(i, p); i = p; }
            else break;
        }
    }
    void sift_down(int i) {
        int n = (int)a_.size();
        while (true) {
            int largest = i, l = 2 * i + 1, r = 2 * i + 2;
            if (l < n) { log("compare", 2, l, largest); if (a_[l].first > a_[largest].first) largest = l; }
            if (r < n) { log("compare", 2, r, largest); if (a_[r].first > a_[largest].first) largest = r; }
            if (largest == i) return;
            swap_at(i, largest);
            i = largest;
        }
    }

public:
    std::vector<HeapStep>* trace = nullptr;   // point at a vector to record steps

    void push(const std::string& id, double priority) {
        if (pos_.contains(id)) { update_key(id, priority); return; }
        a_.push_back({priority, id});
        pos_.put(id, (int)a_.size() - 1);
        log("insert", 1, (double)a_.size() - 1);
        sift_up((int)a_.size() - 1);
    }
    bool peek(std::string& id, double& pr) const {
        if (a_.empty()) return false;
        id = a_[0].second; pr = a_[0].first; return true;
    }
    bool pop_max(std::string& id, double& pr) {
        if (a_.empty()) return false;
        auto top = a_[0];
        auto last = a_.back();
        a_.pop_back();
        pos_.remove(top.second);
        if (!a_.empty()) {
            a_[0] = last;
            pos_.put(last.second, 0);
            log("move_last_to_root", 1, (double)a_.size());
            sift_down(0);
        }
        id = top.second; pr = top.first;
        return true;
    }
    bool update_key(const std::string& id, double priority) {
        const int* ip = pos_.find(id);
        if (!ip) return false;
        int i = *ip;
        double old = a_[i].first;
        a_[i].first = priority;
        log("update", 3, i, old, priority);
        if (priority > old) sift_up(i); else sift_down(i);
        return true;
    }
    bool remove(const std::string& id) {
        const int* ip = pos_.find(id);
        if (!ip) return false;
        int i = *ip, last_i = (int)a_.size() - 1;
        if (i != last_i) swap_at(i, last_i);
        a_.pop_back();
        pos_.remove(id);
        if (i < (int)a_.size()) { sift_up(i); sift_down(i); }
        return true;
    }
    // Bottom-up heap construction in O(n) (Floyd's method).
    void build(const std::vector<std::pair<std::string, double>>& pairs) {
        a_.clear();
        for (auto& p : pairs) a_.push_back({p.second, p.first});
        pos_ = HashMap<std::string, int>(a_.size() * 2 < 16 ? 16 : a_.size() * 2);
        for (int i = 0; i < (int)a_.size(); ++i) pos_.put(a_[i].second, i);
        for (int i = (int)a_.size() / 2 - 1; i >= 0; --i) sift_down(i);
    }
    bool contains(const std::string& id) const { return pos_.contains(id); }
    double priority_of(const std::string& id) const { const int* i = pos_.find(id); return i ? a_[*i].first : -1; }
    // All items from highest to lowest priority, popping from a copy.
    std::vector<std::pair<std::string, double>> ordered() const {
        MaxHeap copy;
        copy.a_ = a_;
        copy.pos_ = HashMap<std::string, int>(a_.size() * 2 < 16 ? 16 : a_.size() * 2);
        for (int i = 0; i < (int)a_.size(); ++i) copy.pos_.put(a_[i].second, i);
        std::vector<std::pair<std::string, double>> out;
        std::string id; double pr;
        while (copy.pop_max(id, pr)) out.push_back({id, pr});
        return out;
    }
    std::vector<std::pair<std::string, double>> array() const {
        std::vector<std::pair<std::string, double>> out;
        for (auto& x : a_) out.push_back({x.second, x.first});
        return out;
    }
    bool is_valid() const {
        for (size_t i = 1; i < a_.size(); ++i) if (a_[(i - 1) / 2].first < a_[i].first) return false;
        return true;
    }
    size_t size() const { return a_.size(); }
};

template <class K, class V>
class MinHeap {
    std::vector<std::pair<K, V>> a_;
    void log(int i, int j) { if (trace) trace->push_back({"swap", (double)i, (double)j, 0, 2}); }

public:
    std::vector<HeapStep>* trace = nullptr;

    void push(const K& key, const V& value) {
        a_.push_back({key, value});
        int i = (int)a_.size() - 1;
        while (i > 0) {
            int p = (i - 1) / 2;
            if (a_[i].first < a_[p].first) { std::swap(a_[i], a_[p]); log(i, p); i = p; }
            else break;
        }
    }
    const std::pair<K, V>& peek() const { return a_[0]; }
    std::pair<K, V> pop() {
        auto top = a_[0];
        auto last = a_.back();
        a_.pop_back();
        if (!a_.empty()) {
            a_[0] = last;
            int i = 0, n = (int)a_.size();
            while (true) {
                int s = i, l = 2 * i + 1, r = 2 * i + 2;
                if (l < n && a_[l].first < a_[s].first) s = l;
                if (r < n && a_[r].first < a_[s].first) s = r;
                if (s == i) break;
                std::swap(a_[i], a_[s]); log(i, s);
                i = s;
            }
        }
        return top;
    }
    bool empty() const { return a_.empty(); }
    size_t size() const { return a_.size(); }
    const std::vector<std::pair<K, V>>& array() const { return a_; }
};

// Top-k largest (label, count) pairs with a min-heap of size k: O(n log k).
inline std::vector<std::pair<std::string, int>> top_k(const std::vector<std::pair<std::string, int>>& pairs, size_t k) {
    MinHeap<int, std::string> h;
    for (auto& p : pairs) {
        if (h.size() < k) h.push(p.second, p.first);
        else if (p.second > h.peek().first) { h.pop(); h.push(p.second, p.first); }
    }
    std::vector<std::pair<std::string, int>> out;
    while (!h.empty()) { auto x = h.pop(); out.insert(out.begin(), {x.second, x.first}); }
    return out;
}

}  // namespace dsa
