// Back-end for the DSA Lab page: exposes the live structures and step traces.
#pragma once
#include "engine.hpp"

namespace lab {
json heap_view(Engine& e, const std::string& office);
json heap_sandbox(const json& values, const std::string& op, double value);
json dijkstra_trace(Engine& e, const std::string& building, const std::string& office);
json hash_view(Engine& e, const std::string& key);
json deadlines(Engine& e, size_t limit = 12);
json linear_view(Engine& e);
json benchmark();                            // our structures against naive list versions
json trie_view(Engine& e, const std::string& prefix, int depth);
}  // namespace lab
