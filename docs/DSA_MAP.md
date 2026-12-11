# CampusPulse: where the data structures are

This is the map from each feature to the data structure behind it, its time complexity and the C++ code that runs it. The same content is in the app on the **DSA Map** page (`/dsa`). Use it for the presentation slides.

## How to show DSA during the demo

1. **DSA switch (top bar, on by default).** Every page shows purple `</>` labels naming the structure behind each panel, plus extra panels such as the staff queue drawn as a max-heap.
2. **DSA Inspector (bottom-left button).** After every click it lists the real operations the C++ server just ran: structure, operation, Big-O and why. It opens by itself after an action such as Submit, Take next ticket or Undo.
3. **Server window.** The `run.bat` console prints the same trace for every request (`[DSA] POST /api/report …`), so the back end can be shown live. Set `CP_DSA_LOG=0` to silence it.
4. **DSA Map page (`/dsa`).** One card per structure with live sizes from the running server, its operations and complexity, what it is used for and why it was chosen.
5. **DSA Lab (`/lab`).** Step-by-step animations: heap push/pop, Dijkstra, Trie search, hash buckets, SLA min-heap, queue and stack, and benchmarks against the C++ standard library.

## The structures (all in `src/dsa/`, written from scratch)

| Structure | File | Key operations | Used for |
|---|---|---|---|
| Hash map (separate chaining, own hash function, doubles at load 0.75) | `hashmap.hpp` | put / get / remove O(1) average | tickets by ID, duplicate check, category → office, keyword index, reporters |
| Indexed max-heap (priority queue + position map) | `heap.hpp` | push, pop, remove, update_key O(log n); top O(1); heapify O(n) | each office's work queue, "Take next ticket", priority rise on "me too" |
| Min-heap | `heap.hpp` | push / pop O(log n); peek O(1) | SLA deadlines and escalation, inside Dijkstra, top-5 hotspots |
| Weighted graph (adjacency list) + Dijkstra | `graph.hpp` | O((V + E) log V) | nearest team for a new ticket, walking directions, live map |
| Trie | `trie.hpp` | insert O(L); starts_with O(L + k) | location autocomplete, campus guide search |
| Queue (circular array) | `linear.hpp` | enqueue / dequeue O(1) | notifications in arrival order |
| Stack | `linear.hpp` | push / pop O(1) | staff undo, rebuilding a Dijkstra path |
| Doubly linked list | `linear.hpp` | push_back O(1); walk O(n) | each ticket's timeline |
| Merge sort (stable) | `sorting.hpp` | O(n log n) | sorting results, escalations, longest delays |
| Binary search | `sorting.hpp` | lower_bound O(log n) | date filters, 14-day trend |
| Top-k with a size-k min-heap | `sorting.hpp` | O(n log k) | problem hotspots |
| Trace recorder | `trace.hpp` | O(1) per record | feeds the DSA Inspector and the server window |

## Feature → data structure → complexity

| Feature | Who | Structures | Time | Code |
|---|---|---|---|---|
| Submit a report | Student | HashMap, Dijkstra, MaxHeap, MinHeap, Queue | O(1) + O((V+E) log V) + O(log n) | `Engine::submit` |
| "Me too" merge | Student | HashMap, MaxHeap | O(1) + O(log n) | `Engine::me_too` |
| Location autocomplete | Student, Guide | Trie | O(L + k) | `Trie::starts_with` |
| Ticket timeline | Everyone | HashMap, Doubly linked list | O(1) + O(n) | `Engine::detail` |
| Work queue, most urgent first | Office staff | MaxHeap | O(1) top, O(log n) update | `office_heaps` |
| Take next ticket | Office staff | MaxHeap | O(1) | `Engine::take_next` |
| Undo | Office staff | Stack | O(1) | `Engine::undo` |
| Mark resolved | Office staff | HashMap, MaxHeap, Stack | O(log n) | `Engine::update_status` |
| Deadlines, escalation up to the Rector | Automatic | MinHeap | O(k log n) | `Engine::sla_check` |
| 24-hour alarm, reminders | Automatic | HashMap, Merge sort, Queue | O(n) + O(n log n) | `Engine::alarm_check`, `send_reminders` |
| Notifications | Everyone | Queue | O(1) each | `Engine::notify`, `dispatch` |
| Keyword search | Everyone | HashMap (inverted index), Merge sort | O(w) + O(n log n) | `Engine::search` |
| Date range filter | Everyone | Binary search | O(log n) | `dsa::range_search` |
| Walking directions | Campus Guide | Dijkstra, Stack | O((V+E) log V) | `Graph::dijkstra`, `path_to` |
| Hotspots (top 5) | Monitor, Rector | HashMap, MinHeap | O(n log 5) | `dsa::top_k` |
| 14-day trend | Monitor, Rector | Binary search | O(28 log n) | `Engine::dashboard` |
| Department accountability | Rector | HashMap, Merge sort | O(n) + O(n log n) | `Engine::oversight` |

## One report, step by step (what the Inspector shows after Submit)

1. `HashMap open_index.find(building|spot|category)`, O(1): is it already open? If yes, merge it and raise its priority.
2. `HashMap category_office.get(category)`, O(1): the category decides the office.
3. `Dijkstra nearest(building, office teams)`, O((V+E) log V): the nearest team by walking distance.
4. `HashMap tickets.put(id)`, O(1): store the ticket and index its words.
5. `MaxHeap push(id, priority)`, O(log n): join the office's work queue.
6. `MinHeap push(deadline, id)`, O(log n): watch the deadline; each miss escalates (head of office → faculty monitor → Rector).
7. `Doubly linked list push_back`, O(1): "Reported" and "Routed" join the history.
8. `Queue enqueue`, O(1): the office and the student are notified in order.

## Why these choices (one line each)

- **Hash map:** every request looks something up, so lookups must be constant time.
- **Max-heap:** staff only ever need the single most urgent job; a heap gives it in O(1) and keeps inserts cheap.
- **Min-heap for deadlines:** the background check only looks at the earliest deadline, so its cost depends on what is overdue, not on the total.
- **Dijkstra:** walkways have real lengths, so the nearest team is a shortest-path problem.
- **Trie:** autocomplete cost depends on what you typed, not on how many rooms exist.
- **Queue / Stack / Linked list:** notifications are FIFO, undo is LIFO, a timeline only grows at the end.
- **Merge sort:** guaranteed O(n log n) and stable.
