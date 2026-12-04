// Prefix tree (Trie) for location autocomplete.
//
// Children are stored in our own HashMap. A node that ends a key keeps the
// original display strings so results keep their capitals. Every phrase is
// also indexed from the start of each word, so typing "lab" finds
// "Engineering Labs · Lab 3".
#pragma once
#include <cctype>
#include <string>
#include <vector>

#include "hashmap.hpp"
#include "sorting.hpp"

namespace dsa {

class Trie {
    struct Node {
        HashMap<char, Node*> children{4};
        std::vector<std::string> values;      // display strings ending here
        ~Node() { children.for_each([](const char&, Node* const& c) { delete c; }); }
    };
    Node* root_ = new Node();

    static std::vector<std::pair<char, Node*>> sorted_children(const Node* n, bool reverse) {
        return merge_sort(n->children.items(), [reverse](const std::pair<char, Node*>& a, const std::pair<char, Node*>& b) {
            return reverse ? a.first > b.first : a.first < b.first;
        });
    }
    void insert_key(const std::string& key, const std::string& value) {
        Node* node = root_;
        for (char ch : key) {
            Node** nxt = node->children.find(ch);
            if (!nxt) { Node* fresh = new Node(); node->children.put(ch, fresh); ++node_count; node = fresh; }
            else node = *nxt;
        }
        for (auto& v : node->values) if (v == value) return;
        node->values.push_back(value);
    }
    const Node* find(const std::string& prefix, std::string& path) const {
        const Node* node = root_;
        for (char ch : norm(prefix)) {
            Node* const* nxt = node->children.find(ch);
            if (!nxt) return nullptr;
            node = *nxt;
            path.push_back(ch);
        }
        return node;
    }

public:
    int node_count = 1, word_count = 0;

    Trie() = default;
    Trie(const Trie&) = delete;
    Trie& operator=(const Trie&) = delete;
    ~Trie() { delete root_; }

    // lower-case, keep letters, digits and spaces, trim
    static std::string norm(const std::string& s) {
        std::string out;
        for (unsigned char c : s) if (c < 128 && (std::isalnum(c) || c == ' ')) out.push_back((char)std::tolower(c));
        size_t a = out.find_first_not_of(' '), b = out.find_last_not_of(' ');
        if (a == std::string::npos) return "";
        std::string t = out.substr(a, b - a + 1), squeezed;      // collapse double spaces
        for (char c : t) if (!(c == ' ' && !squeezed.empty() && squeezed.back() == ' ')) squeezed.push_back(c);
        return squeezed;
    }
    // Insert the whole phrase and every suffix that starts at a word.
    void insert(const std::string& display) {
        std::string n = norm(display);
        std::vector<size_t> starts{0};
        for (size_t i = 0; i < n.size(); ++i) if (n[i] == ' ') starts.push_back(i + 1);
        for (size_t s : starts) if (s < n.size()) insert_key(n.substr(s), display);
        ++word_count;
    }
    // Insert one key exactly as given (no suffixes); used by the benchmark.
    void insert_whole(const std::string& display) { insert_key(norm(display), display); ++word_count; }

    std::vector<std::string> starts_with(const std::string& prefix, size_t limit = 8) const {
        std::string path;
        const Node* node = find(prefix, path);
        std::vector<std::string> out;
        if (!node || norm(prefix).empty()) return out;
        HashMap<std::string, bool> seen;
        std::vector<const Node*> stack{node};                     // DFS with an explicit stack
        while (!stack.empty() && out.size() < limit) {
            const Node* cur = stack.back(); stack.pop_back();
            for (auto& v : cur->values) if (!seen.contains(v)) { seen.put(v, true); out.push_back(v); }
            for (auto& [ch, child] : sorted_children(cur, true)) stack.push_back(child);
        }
        if (out.size() > limit) out.resize(limit);
        return out;
    }

    struct View { char ch; bool end; std::vector<View> children; int more; };
    struct Explain { std::string path; bool matched; std::vector<View> subtree; std::vector<std::string> results; int nodes; };

    // Walked path and a small subtree (at most `budget` nodes) for the DSA Lab view.
    Explain explain(const std::string& prefix, int depth = 5, size_t max_children = 6, int budget = 36) const {
        Explain e;
        const Node* node = find(prefix, e.path);
        e.matched = node != nullptr;
        e.nodes = node_count;
        int left = budget;
        std::function<std::vector<View>(const Node*, int)> sub = [&](const Node* n, int d) {
            std::vector<View> res;
            auto kids = sorted_children(n, false);
            for (size_t i = 0; i < kids.size() && i < max_children; ++i) {
                if (left <= 0) break;
                --left;
                bool expand = d > 0 && left > 0;
                View v{kids[i].first, !kids[i].second->values.empty(), {}, 0};
                if (expand) v.children = sub(kids[i].second, d - 1);
                v.more = (int)kids[i].second->children.size() - (int)v.children.size();
                res.push_back(std::move(v));
            }
            return res;
        };
        if (node) { e.subtree = sub(node, depth); e.results = starts_with(prefix); }
        return e;
    }
};

}  // namespace dsa
