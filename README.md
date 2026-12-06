# CampusPulse

**Report it. Route it. Resolve it.** A web platform for NUTECH University on which students report campus problems, the system routes each report to the responsible office and its nearest repair team, ranks the work by urgency, and escalates anything that misses its deadline to senior faculty. It also includes a Campus Guide with walking directions on the real NUTECH map.

The whole back end is written in **C++17**, and every data structure is written from scratch for the Data Structures and Algorithms course.

**Team:** Muhammad Abdullah Ali (F25609048) · Abdullah Faheem Qasim (F25609030)
**Instructor:** Ma'am Tabinda · **Course:** Data Structures and Algorithms

---

## Run it

**Windows, no installs:** double-click `run.bat`. It starts `bin\CampusPulse.exe` and opens http://127.0.0.1:5000 in your browser. Close the black window to stop the server.

**First time on your PC:** unzip the folder where you keep projects (for example `Documents\CampusPulse`) and double-click `setup_pc.bat`. It checks Git, keeps the included Git history, builds the source and runs the tests if CMake is installed, and opens the folder in VS Code.

**Build from source** (Windows with Visual Studio 2019/2022 or MinGW-w64, or Linux/macOS with g++/clang):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release      # run the tests
./build/CampusPulse                      # Windows: build\Release\CampusPulse.exe
```

On Windows you can also double-click `build.bat`. In VS Code (with the C/C++ and CMake Tools extensions) press **Ctrl + Shift + B** to build and **F5** to debug.

The first run creates `instance/campuspulse.db` and fills it with about 120 realistic tickets from the last three weeks. Start again with fresh demo data with `CampusPulse --reset`. Use another port with `set PORT=5050` (Windows) or `PORT=5050 ./build/CampusPulse`.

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

18 GoogleTest tests in `tests/`. Each data structure is checked against the C++ standard library (`std::map`, `std::priority_queue`, `std::sort`, `std::lower_bound`, and Bellman-Ford for Dijkstra). Integration tests cover the full report → merge → route → escalate → resolve → undo → reopen → confirm flow, SLA escalation with the time machine, restart recovery, search and the dashboard, and that every place on the campus map is reachable.

---

## What each role sees

| Role | Pages |
|---|---|
| **Student** | Report an issue (category tiles, Trie autocomplete for the location, severity, anonymous option, live routing preview and priority formula, duplicate warning). My Tickets (progress, confirm and rate, or reopen). Campus Issues board with “me too”. |
| **Office staff** | Work queue ordered by the office's max-heap, “Take the most urgent ticket”, one-click status changes, live heap diagram, undo stack. |
| **Faculty monitor** | Operations dashboard (KPIs, campus health gauge, 14-day trend, report heatmap, category donut, hotspots, escalations, office load, live activity), manual escalation and reassignment, monthly CSV export, and a **time machine** that fast-forwards the clock to show SLA escalation live. |
| **Everyone** | **Campus Guide** (real NUTECH map, search, walking directions), Live Campus Map (open issues per building, animated Dijkstra to the nearest team), the **DSA Lab** and a **Ctrl + K** command palette. |

### Design

The front end is a glass-style dashboard themed on the campus: a slowly drifting colour mesh behind frosted glass cards, a floating **dock** on the left (pages, search, light/dark, colour palette, notifications), sliding pill tabs, and headings that rise in letter by letter.

- **Live campus blueprint**: the greeting banner and the sign-in screen show the real NUTECH map as a blueprint, with Dijkstra walking routes drawn across it.
- **Four colour palettes** (Campus green, Ocean, Dusk, Mono), each in light and dark. Pick one from the palette button in the dock; the choice is remembered.
- **Monitor dashboard**: a *campus health* gauge (SLA, overdue share and ratings combined into a score out of 100), a weekday × time-of-day heatmap of when problems are reported, a category donut, mini charts inside the KPI tiles, and numbers that count up.
- **Live counter** of open issues in the page header, updated every few seconds.
- **Your own campus photos**: drop `.jpg` or `.png` files into `static/img/campus/` and they appear with no rebuild. `hero.jpg` goes behind the student greeting; every other photo becomes a crossfading slideshow on the sign-in screen. See `static/img/campus/README.txt`.

### Campus Guide (real NUTECH map)

The map is drawn from the real campus on IJP Road, Islamabad: the boundary, internal roads and sports grounds come from OpenStreetMap, and building footprints were traced from satellite imagery as an original illustration. Building names are indicative for the demo.

- **Search** any building, room or facility. Rooms are matched by our Trie; press `/` to jump to the search box.
- **Place cards** with opening hours, facilities, rooms, open issues and a one-click “Report a problem” for that building.
- **Walking directions**: Dijkstra (with our min-heap) finds the shortest walk. The route animates with a walker, the steps say *continue*, *bear left* or *turn right* at each landmark, and the time assumes 80 m per minute.
- **On your way** warnings: open tickets for leaks, power, lighting or safety on buildings along the route.
- Links: `/guide?place=library` opens a place, `/guide?from=main_gate&to=medical` opens directions.

### DSA Lab

A page that shows the C++ structures working on the live data: the priority max-heap (push and popMax with every compare and swap), Dijkstra step by step, the Trie path and subtree for a prefix, the hash map's buckets and a step-by-step `get(key)`, the SLA min-heap with lazy deletion, the notification queue and undo stacks, and live **benchmarks** of our structures against naive lists at n = 1,000, 5,000 and 20,000.

---

## Where each data structure is used

All of these are in `src/dsa/` and use no standard-library equivalents (`std::unordered_map`, `std::priority_queue`, `std::sort` and so on are only used in the tests, as references).

| Structure | File | Used for | Cost |
|---|---|---|---|
| Hash map (separate chaining, polynomial hash with a 64-bit mix, resize at load 0.75) | `hashmap.hpp` | Ticket store by ID; duplicate index (building, spot, category) → ticket; category → office; keyword index; per-building counts; heap position map; graph adjacency | O(1) average |
| Max-heap with position map | `heap.hpp` | One priority queue per office; update-key when a “me too” raises priority; remove on resolve; bottom-up rebuild hourly | O(log n); build O(n) |
| Min-heap | `heap.hpp` | SLA deadlines with lazy deletion; Dijkstra's frontier; top-k hotspots | O(log n); peek O(1) |
| Weighted graph + Dijkstra | `graph.hpp` | Nearest repair team and Campus Guide walking directions (16 buildings, 11 team bases, 47 walkways, weights in metres) | O((V+E) log V) |
| Trie (children in our hash map) | `trie.hpp` | Location autocomplete; matches the start of any word | O(L + k) |
| Queue (circular array) | `linear.hpp` | FIFO notification delivery | O(1) |
| Stack | `linear.hpp` | Staff undo of status changes | O(1) |
| Doubly linked list | `linear.hpp` | Ticket timeline (history) | append O(1) |
| Merge sort, binary search | `sorting.hpp` | Sorting every list and table (stable); date-range filters and the daily trend buckets | O(n log n); O(log n) |

**Priority score:** `P = 10×S + 3×min(R,10) + min(H,48)/2 + 5×C`, where S is severity (1 to 4), R the number of students who reported it, H the hours waiting and C = 1 for critical places (Engineering Labs, Examination Hall, Medical Centre).

**Deadlines:** Critical 4 h, High 24 h, Medium 72 h, Low 7 days. A missed deadline escalates to level 2 (head of office), and a ticket still open one more SLA period later escalates to level 3 (faculty monitor). A background thread checks the top of the deadline min-heap every 5 seconds.

---

## Project structure

```
CampusPulse/
├── src/
│   ├── dsa/             hand-written data structures (see table above)
│   ├── engine.*         core logic: submit, merge, route, prioritise, escalate, search, analytics
│   ├── main.cpp         web server: pages, JSON API, sessions, CSRF, roles, background SLA thread
│   ├── campus*.cpp      real NUTECH map (OSM geometry), buildings, team bases, walkways, offices, categories
│   ├── lab.*            traces and benchmarks for the DSA Lab
│   ├── seed*.cpp        demo accounts and tickets
│   ├── db.hpp           small SQLite wrapper (prepared statements only)
│   └── auth.hpp         SHA-256, HMAC and PBKDF2 password hashing
├── tests/               GoogleTest suite
├── templates/           HTML pages (inja templates)
├── static/              CSS, JavaScript, Chart.js, Inter and Urbanist fonts, icons, img/campus/ for your photos
├── third_party/         Crow, Asio, inja, nlohmann/json, SQLite, GoogleTest (bundled, no downloads)
├── bin/CampusPulse.exe  ready-made Windows build
├── CMakeLists.txt       build for Windows, Linux and macOS
├── .vscode/             build, test and debug configurations
└── run.bat · build.bat · setup_pc.bat · run.sh
```

SQLite is the permanent store. On start-up every ticket is loaded into the in-memory structures, so nothing is lost after a restart.

**Security:** PBKDF2-HMAC-SHA256 password hashes with a random salt, server-side sessions in HTTP-only cookies, role checks on every page and API call, CSRF tokens on every POST, parameterised SQL, and HTML escaping of all user text. Anonymous reporters are hidden from office staff and other students; only the faculty monitor sees the name.

**Tech stack:** C++17 · Crow (HTTP server) · SQLite · inja templates · nlohmann/json · GoogleTest · CMake · HTML, CSS and JavaScript front end with Chart.js.

**Third-party code (bundled, works offline):** Crow (BSD-3), Asio (Boost licence), inja (MIT), nlohmann/json (MIT), SQLite (public domain), GoogleTest (BSD-3), Chart.js 4.4.1 (MIT), Inter and Urbanist fonts (SIL OFL), Lucide icons (ISC). The glass dashboard look was inspired by the open “Corbel” sales dashboard design by Code and Chill; all CampusPulse code and styles were written for this project. Campus geometry © OpenStreetMap contributors (ODbL).
