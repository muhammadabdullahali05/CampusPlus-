// DSA trace: records each data-structure operation performed while the server
// handles one request, so the web page (DSA Inspector) and the server window can
// show exactly which structure did the work and what it cost.
//
//   dsa::TraceScope scope;                    // start recording (one per request)
//   dsa::trace("MaxHeap", "push(CP-1120)", "O(log n)", "n = 12 in Electrical");
//   scope.ops                                 // everything recorded so far
//
// The pointer is thread_local, so the background SLA thread and other requests
// never mix their records. Recording is capped so a request can never grow it
// without bound.
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace dsa {

struct TraceOp {
    std::string ds;     // data structure or algorithm, e.g. "MaxHeap", "Dijkstra"
    std::string op;     // operation, e.g. "push(CP-1120)"
    std::string cost;   // time complexity, e.g. "O(log n)"
    std::string note;   // plain-English reason or size, e.g. "n = 12 tickets in Electrical"
};

inline thread_local std::vector<TraceOp>* g_trace = nullptr;

inline void trace(std::string ds, std::string op, std::string cost, std::string note = "") {
    if (g_trace && g_trace->size() < 40)
        g_trace->push_back({std::move(ds), std::move(op), std::move(cost), std::move(note)});
}

inline bool tracing() { return g_trace != nullptr; }

class TraceScope {
    std::vector<TraceOp>* prev_;
public:
    std::vector<TraceOp> ops;
    TraceScope() : prev_(g_trace) { g_trace = &ops; }
    ~TraceScope() { g_trace = prev_; }
    TraceScope(const TraceScope&) = delete;
    TraceScope& operator=(const TraceScope&) = delete;
};

}  // namespace dsa
