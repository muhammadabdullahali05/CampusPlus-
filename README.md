# Campus Complaint Management System (CCMS)

A web platform for NUTECH University on which students report campus problems, the system routes each report to the responsible office and its nearest repair team, ranks the work by urgency, and escalates anything that misses its deadline to senior faculty. Every stage runs on a data structure written from scratch for the Data Structures and Algorithms course.

**Team:** Muhammad Abdullah Ali (F25609048) · Abdullah Faheem Qasim (F25609030)
**Instructor:** Ma'am Tabinda · **Course:** Data Structures and Algorithms

---

## Run it

Requirements: Python 3.10 or newer (Git and VS Code recommended).

**First time on your PC:** unzip the folder where you keep projects (for example `Documents\CCMS-NUTECH`) and double-click `setup_pc.bat`. It checks Git and Python, keeps the included Git history (or creates a repository), installs the packages, runs the tests and opens the folder in VS Code. In VS Code press **F5** (“CCMS: run web app”) to start the server with the debugger.

**Windows:** double-click `run.bat`. It installs Flask, starts the server and opens the browser.

**Any system:**

```bash
pip install -r requirements.txt
python app.py
```

Open http://127.0.0.1:5000.

The first run creates `instance/ccms.db` and fills it with about 120 realistic tickets from the last three weeks. To start again with fresh demo data (timestamps relative to today), run `python app.py --reset`.

### Demo accounts (password `demo123` for all)

| Role | Username | Who |
|---|---|---|
| Student | `ali` | Muhammad Abdullah Ali |
| Student | `faheem` | Abdullah Faheem Qasim |
| Student | `student` | Demo Student |
| Office staff | `maintenance`, `electrical`, `it`, `housekeeping`, `security`, `hostel` | One per office |
| Faculty monitor | `monitor` | Director Facilities |

The login page has one-click buttons for the main accounts.

### Tests

```bash
python -m pytest -q
```

19 tests. Each data structure is checked against Python's built-ins (`dict`, `heapq`, `bisect`, `sorted`, Bellman-Ford for Dijkstra), and integration tests cover the full report → merge → route → escalate → resolve → undo → reopen → confirm flow, restart recovery, the web API (login, roles, CSRF) and the Campus Guide (every place reachable, route distances match the graph).

---

## What each role sees

| Role | Pages |
|---|---|
| **Student** | Report an issue (category tiles, Trie autocomplete for the location, severity, anonymous option, live routing preview and priority formula, duplicate warning). My Tickets (progress, confirm and rate, or reopen). Campus Issues board with “me too”. |
| **Office staff** | Work queue ordered by the office's max-heap, “Take the most urgent ticket”, one-click status changes, live heap diagram, undo stack. |
| **Faculty monitor** | Operations dashboard (KPIs, 14-day trend, hotspots, escalations, office load, categories, live activity), manual escalation and reassignment, monthly CSV export, and a **time machine** that fast-forwards the clock to show SLA escalation live. |
| **Everyone** | **Campus Guide** (real NUTECH map, search, walking directions), Live Campus Map (open issues per building, animated Dijkstra to the nearest team), the **DSA Lab** and a **Ctrl + K** command palette. |

### Campus Guide (real NUTECH map)

The map is drawn from the real campus on IJP Road, Islamabad: the boundary, internal roads and sports grounds come from OpenStreetMap, and building footprints were traced from satellite imagery as an original illustration. Building names are indicative for the demo.

- **Search** any building, room or facility. Rooms are matched by our Trie; press `/` to jump to the search box.
- **Place cards** with opening hours, facilities, rooms, open issues and a one-click “Report a problem” for that building.
- **Walking directions**: pick From and To and our Dijkstra (with our min-heap) finds the shortest walk. The route animates with a walker, the steps say *continue*, *bear left* or *turn right* at each landmark, and the time assumes 80 m per minute.
- **On your way** warnings: open tickets for leaks, power, lighting or safety on buildings along the route.
- Filter by category (academic, labs, hostels, food, health, sports, worship, services), zoom and drag, and toggle reported issues, service points and walking distances.
- Links: `/guide?place=library` opens a place, `/guide?from=main_gate&to=medical` opens directions.

### DSA Lab

A page that shows the structures working on the live data:

- **Priority Max-Heap**: load any office's real heap, then `push` or `popMax` and watch each compare and swap, with the pseudo-code line highlighted.
- **Dijkstra Routing**: step through the algorithm on the campus graph with a live distance table.
- **Trie Search**: type a prefix and see the path walked and the subtree below it.
- **Hash Map**: bucket chart of the ticket store, load factor and a step-by-step `get(key)`.
- **SLA Min-Heap**: next deadlines, heap array and lazy-deleted entries.
- **Queue & Stack**: the circular notification queue and every staff undo stack.
- **Benchmarks**: our structures against naive lists at n = 1,000, 5,000 and 20,000, measured live.

---

## Where each data structure is used

All of these are in `ccms/dsa/` and use no library equivalents (`dict`, `heapq`, `bisect` and `sorted` are only used in the tests as references).

| Structure | File | Used for | Cost |
|---|---|---|---|
| Hash map (separate chaining, polynomial hash, resize at load 0.75) | `hashmap.py` | Ticket store by ID; duplicate index (building, spot, category) → ticket; category → office; keyword index; per-building counts; heap position map; graph adjacency | O(1) average |
| Max-heap with position map | `heap.py` | One priority queue per office; update-key when a “me too” raises priority; remove on resolve; bottom-up rebuild hourly | O(log n); build O(n) |
| Min-heap | `heap.py` | SLA deadlines with lazy deletion; Dijkstra's frontier; top-k hotspots | O(log n); peek O(1) |
| Weighted graph + Dijkstra | `graph.py` | Nearest repair team and Campus Guide walking directions on the real campus (16 buildings, 11 team bases, 47 walkways, weights in metres) | O((V+E) log V) |
| Trie (children in our hash map) | `trie.py` | Location autocomplete; matches the start of any word | O(L + k) |
| Queue (circular array) | `linear.py` | FIFO notification delivery | O(1) |
| Stack | `linear.py` | Staff undo of status changes | O(1) |
| Doubly linked list | `linear.py` | Ticket timeline (history) | append O(1) |
| Merge sort, binary search | `sorting.py` | Sorting every list and table (stable); date-range filters and the daily trend buckets | O(n log n); O(log n) |

**Priority score** (Section 7.3 of the proposal): `P = 10×S + 3×min(R,10) + min(H,48)/2 + 5×C`, where S is severity (1 to 4), R the number of students who reported it, H the hours waiting and C = 1 for critical places (Engineering Labs, Examination Hall, Medical Centre).

**Deadlines:** Critical 4 h, High 24 h, Medium 72 h, Low 7 days. A missed deadline escalates to level 2 (head of office), and a ticket still open one more SLA period later escalates to level 3 (faculty monitor). A background job checks the top of the deadline min-heap every 5 seconds.

---

## Project structure

```
ccms_app/
├── app.py               Flask routes, JSON API, auth, background SLA worker
├── ccms/
│   ├── dsa/             hand-written data structures (see table above)
│   ├── engine.py        core logic: submit, merge, route, prioritise, escalate, search, analytics
│   ├── campus.py        real NUTECH map (OSM geometry), buildings, team bases, walkways, offices, categories
│   ├── lab.py           traces and benchmarks for the DSA Lab
│   └── seed.py          demo accounts and tickets
├── templates/           Jinja2 pages
├── static/              CSS, JavaScript, Chart.js, Inter font, icons
├── tests/               pytest suite
├── .vscode/             run/debug configurations and test settings for VS Code
├── setup_pc.bat         one-time setup on Windows (Git, packages, tests, VS Code)
└── run.bat / run.sh     start the server
```

SQLite is the permanent store. On start-up every ticket is loaded into the in-memory structures, so nothing is lost after a restart.

**Security:** salted password hashes (Werkzeug), role checks on every page and API call, CSRF tokens on every POST, parameterised SQL, auto-escaped templates, HTTP-only session cookies. Anonymous reporters are hidden from office staff and other students; only the faculty monitor sees the name.

**Third-party assets (bundled, work offline):** Flask, Chart.js 4.4.1 (MIT), Inter font (SIL OFL), Lucide icons (ISC). Campus geometry © OpenStreetMap contributors (ODbL).
