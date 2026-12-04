// Hash map with separate chaining, written from scratch.
//
// Each bucket is a singly linked chain of nodes. Strings use a polynomial
// rolling hash (h = h * 31 + c, mod 2^61 - 1) followed by the splitmix64
// finaliser, so similar keys such as CP-1041 and CP-1042 land in far-apart
// buckets. The table doubles when the load factor passes 0.75, so put / get /
// remove stay O(1) on average.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace dsa {

inline uint64_t mix64(uint64_t h) {
    h ^= h >> 30; h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27; h *= 0x94D049BB133111EBULL;
    return h ^ (h >> 31);
}
constexpr uint64_t MERSENNE61 = 2305843009213693951ULL;   // 2^61 - 1

inline uint64_t mulmod61(uint64_t a, uint64_t b) {
    return (uint64_t)(((unsigned __int128)a * b) % MERSENNE61);
}
inline uint64_t poly_hash(const std::string& s) {
    uint64_t h = 0;
    for (unsigned char c : s) h = (mulmod61(h, 31) + c) % MERSENNE61;
    return mix64(h);
}
inline uint64_t poly_hash(long long x) { return mix64((uint64_t)x); }
inline uint64_t poly_hash(int x) { return mix64((uint64_t)(long long)x); }
inline uint64_t poly_hash(char c) { return mix64((uint64_t)(unsigned char)c); }
inline uint64_t poly_hash(const std::pair<std::string, std::string>& p) {
    uint64_t h = 7;
    h = (mulmod61(h, 1000003) + poly_hash(p.first) % MERSENNE61) % MERSENNE61;
    h = (mulmod61(h, 1000003) + poly_hash(p.second) % MERSENNE61) % MERSENNE61;
    return mix64(h);
}

template <class K, class V>
class HashMap {
    struct Node {
        K key; V value; Node* next;
        Node(const K& k, const V& v, Node* n) : key(k), value(v), next(n) {}
    };
    std::vector<Node*> buckets_;
    size_t size_ = 0;

    size_t index(const K& key) const { return poly_hash(key) % buckets_.size(); }

    void resize(size_t new_cap) {
        std::vector<Node*> old;
        old.swap(buckets_);
        buckets_.assign(new_cap, nullptr);
        for (Node* head : old) {
            Node* n = head;
            while (n) {                                  // re-link every node into its new bucket
                Node* next = n->next;
                size_t i = index(n->key);
                n->next = buckets_[i];
                buckets_[i] = n;
                n = next;
            }
        }
        ++resizes;
    }
    void free_all() {
        for (Node*& head : buckets_) {
            while (head) { Node* n = head->next; delete head; head = n; }
        }
        size_ = 0;
    }

public:
    static constexpr double MAX_LOAD = 0.75;
    int resizes = 0;

    explicit HashMap(size_t capacity = 16) : buckets_(capacity < 4 ? 4 : capacity, nullptr) {}
    ~HashMap() { free_all(); }
    HashMap(const HashMap& o) : buckets_(o.buckets_.size(), nullptr), resizes(o.resizes) {
        o.for_each([&](const K& k, const V& v) { put(k, v); });
    }
    HashMap& operator=(const HashMap& o) {
        if (this != &o) { free_all(); buckets_.assign(o.buckets_.size(), nullptr); resizes = o.resizes;
                          o.for_each([&](const K& k, const V& v) { put(k, v); }); }
        return *this;
    }
    HashMap(HashMap&& o) noexcept : buckets_(std::move(o.buckets_)), size_(o.size_), resizes(o.resizes) {
        o.buckets_.assign(4, nullptr); o.size_ = 0;
    }
    HashMap& operator=(HashMap&& o) noexcept {
        if (this != &o) { free_all(); buckets_ = std::move(o.buckets_); size_ = o.size_; resizes = o.resizes;
                          o.buckets_.assign(4, nullptr); o.size_ = 0; }
        return *this;
    }

    void put(const K& key, const V& value) {
        size_t i = index(key);
        for (Node* n = buckets_[i]; n; n = n->next)
            if (n->key == key) { n->value = value; return; }
        buckets_[i] = new Node(key, value, buckets_[i]);
        ++size_;
        if ((double)size_ / buckets_.size() > MAX_LOAD) resize(buckets_.size() * 2);
    }
    V* find(const K& key) {
        for (Node* n = buckets_[index(key)]; n; n = n->next)
            if (n->key == key) return &n->value;
        return nullptr;
    }
    const V* find(const K& key) const {
        for (Node* n = buckets_[index(key)]; n; n = n->next)
            if (n->key == key) return &n->value;
        return nullptr;
    }
    V get(const K& key, const V& dflt = V()) const { const V* v = find(key); return v ? *v : dflt; }
    bool contains(const K& key) const { return find(key) != nullptr; }
    bool remove(const K& key) {
        size_t i = index(key);
        Node* prev = nullptr;
        for (Node* n = buckets_[i]; n; prev = n, n = n->next) {
            if (n->key == key) {
                (prev ? prev->next : buckets_[i]) = n->next;
                delete n; --size_;
                return true;
            }
        }
        return false;
    }
    void clear() { free_all(); }
    size_t size() const { return size_; }
    size_t capacity() const { return buckets_.size(); }
    double load_factor() const { return (double)size_ / buckets_.size(); }

    template <class F> void for_each(F f) const {
        for (Node* head : buckets_) for (Node* n = head; n; n = n->next) f(n->key, n->value);
    }
    template <class F> void for_each_mut(F f) {
        for (Node* head : buckets_) for (Node* n = head; n; n = n->next) f(n->key, n->value);
    }
    std::vector<K> keys() const { std::vector<K> out; for_each([&](const K& k, const V&) { out.push_back(k); }); return out; }
    std::vector<std::pair<K, V>> items() const {
        std::vector<std::pair<K, V>> out; for_each([&](const K& k, const V& v) { out.emplace_back(k, v); }); return out;
    }

    // --- DSA Lab helpers ---
    struct Probe { std::string key; uint64_t hash; size_t capacity, bucket; std::vector<std::string> chain; bool found; };
    template <class ToStr> Probe probe(const K& key, ToStr str) const {
        Probe p{str(key), poly_hash(key), buckets_.size(), 0, {}, false};
        p.bucket = p.hash % buckets_.size();
        for (Node* n = buckets_[p.bucket]; n; n = n->next) {
            p.chain.push_back(str(n->key));
            if (n->key == key) { p.found = true; break; }
        }
        return p;
    }
    std::vector<int> bucket_lengths() const {
        std::vector<int> out;
        for (Node* head : buckets_) { int c = 0; for (Node* n = head; n; n = n->next) ++c; out.push_back(c); }
        return out;
    }
    template <class ToStr> std::vector<std::string> bucket_keys(size_t i, ToStr str) const {
        std::vector<std::string> out;
        if (i < buckets_.size()) for (Node* n = buckets_[i]; n; n = n->next) out.push_back(str(n->key));
        return out;
    }
};

}  // namespace dsa
