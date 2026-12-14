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
| Rector | `rector` | Office of the Rector (leadership oversight) |

There are **two portals**. Open `http://localhost:5000/login` and choose one:

- **Student portal** (`/student/login`): students report and track issues.
- **Admin portal** (`/admin/login`): the offices, the faculty monitor and the Rector, with a sidebar layout. The Rector's oversight page and the operations dashboard live here.

Each portal only accepts its own accounts, and each sign-in page has one-click buttons for its demo accounts.

### Tests

23 GoogleTest tests in `tests/`. Each data structure is checked against the C++ standard library (`std::map`, `std::priority_queue`, `std::sort`, `std::lower_bound`, and Bellman-Ford for Dijkstra). Integration tests cover the full report → merge → route → escalate → resolve → undo → reopen → confirm flow, SLA escalation with the time machine up to the Rector, automatic and manual reminders, the 24-hour alarm, the DSA trace, the oversight report, upgrading an older database, restart recovery, search and the dashboard, and that every place on the campus map is reachable.

---

## Data structures on screen

DSA is the centre of this project, so the app shows it while you use it. Full map: [docs/DSA_MAP.md](docs/DSA_MAP.md).

- **DSA switch** in the top bar (on by default) labels every panel with the structure behind it.
- **DSA Inspector** (bottom-left button) lists the real operations the C++ server ran for each action: structure, operation, Big-O and why. The server records them with `src/dsa/trace.hpp` and sends them with every answer.
- **Server window** prints the same trace for each request (`[DSA] POST /api/report …`). `CP_DSA_LOG=0` turns it off.
- **DSA Map** page (`/dsa`): every structure with live sizes, operations, uses and reasons, plus the feature → structure → complexity table.
- **DSA Lab** (`/lab`): animations and benchmarks.

---

## What each role sees

| Role | Pages |
|---|---|
| **Student** | Report an issue (category tiles, Trie autocomplete for the location, severity, anonymous option, live routing preview and priority formula, duplicate warning). My Tickets (progress, confirm and rate, or reopen). Campus Issues board with “me too”. |
| **Office staff** | A **24-hour alarm** on every page: anything still unresolved a day after it was reported makes a flashing red bar and a siren sound until someone presses Acknowledge (it rings again an hour later if still open, and clears only when the issue is resolved). Work queue ordered by the office's max-heap, “Take the most urgent ticket”, one-click status changes, live heap diagram, undo stack. |
| **Faculty monitor** | Operations dashboard (KPIs, campus health gauge, 14-day trend, report heatmap, category donut, hotspots, escalations, office load, live activity), manual escalation and reassignment, monthly CSV export, and a **time machine** that fast-forwards the clock to show SLA escalation live. |
| **Rector** | **Oversight** page: a plain verdict (are problems being solved?), unresolved and overdue counts, tickets on the Rector's desk, students waiting, fixes not yet confirmed by students, a department accountability table (open, overdue, longest delay, on-time rate, average fix time, student-confirmed fixes, reopened, reminders sent), the longest delays with an Escalate button, a **Remind** button per department and the reminder log. The Rector can also open the operations dashboard. The faculty monitor sees the oversight page too. |
| **Everyone** | **Campus Guide** (real NUTECH map, search, walking directions), Live Campus Map (open issues per building, animated Dijkstra to the nearest team), the **DSA Lab** and a **Ctrl + K** command palette. |

### Design

NUTECH deep forest green on a warm off-white background, with brass as the only accent colour. A matching dark theme is one click away (sun / moon button, or press **T**). Inter for text, monospace only for ticket IDs such as `CP-1120`. Statistics sit in one divided strip instead of separate tiles, and each page is laid out for its own job: the student dashboard puts your tickets, deadlines, quick-report categories and trending issues first; staff get a ranked work queue; the monitor gets charts.

- **Motion**: page fade-in and fade-out, a sliding underline in the top navigation, animated menus, counters, toasts and dialogs, segmented filters with a sliding plate, skeleton rows while lists load, and a walking route drawn across the campus plan on the sign-in screen. It uses Motion 11 (`static/vendor/motion-11.11.17.min.js`, MIT licence alongside), loaded as a plain script, so nothing needs npm. Everything is switched off when the system asks for reduced motion.

- **Show data structures**: open the account menu (your name, top right) and switch it on. Every page then shows which data structure powers each part (heap, Dijkstra, hash map, linked list, stack), the priority score, and extra panels such as the staff queue drawn as a max-heap. It stays off for normal use and is remembered per browser. Use it during the viva.
- **Monitor dashboard**: campus health score (SLA, overdue share and ratings combined, out of 100), a weekday × time-of-day heatmap of when problems are reported, reports by category, escalations and office workload.
- **Your own campus photos**: drop `.jpg` or `.png` files into `static/img/campus/` and they appear with no rebuild. Every photo except `hero.jpg` becomes a slideshow on the sign-in screen. See `static/img/campus/README.txt`.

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

**Deadlines:** Critical 4 h, High 24 h, Medium 72 h, Low 7 days. A missed deadline escalates to level 2 (head of office), one more missed period to level 3 (faculty monitor), and a third to level 4 (the Rector), who is notified directly. Offices also get automatic reminders of their pending work: every 12 h, every 4 h once anything is overdue, and every 2 h when 3 or more are overdue or the monitor or Rector is involved; when 3 or more pile up, the Rector and monitor are told as well. The staff work queue shows a reminder banner whose tone rises with the backlog. A fix only counts as done once the reporting student confirms it. A background thread checks the top of the deadline min-heap every 5 seconds.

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
├── static/              CSS, JavaScript, Chart.js, Inter font, icons, img/campus/ for your photos
├── third_party/         Crow, Asio, inja, nlohmann/json, SQLite, GoogleTest (bundled, no downloads)
├── bin/CampusPulse.exe  ready-made Windows build
├── CMakeLists.txt       build for Windows, Linux and macOS
├── .vscode/             build, test and debug configurations
└── run.bat · build.bat · setup_pc.bat · run.sh
```

SQLite is the permanent store. On start-up every ticket is loaded into the in-memory structures, so nothing is lost after a restart.

**Security:** PBKDF2-HMAC-SHA256 password hashes with a random salt, server-side sessions in HTTP-only cookies, role checks on every page and API call, CSRF tokens on every POST, parameterised SQL, and HTML escaping of all user text. Anonymous reporters are hidden from office staff and other students; only the faculty monitor sees the name.

**Tech stack:** C++17 · Crow (HTTP server) · SQLite · inja templates · nlohmann/json · GoogleTest · CMake · HTML, CSS and JavaScript front end with Chart.js.

**Third-party code (bundled, works offline):** Crow (BSD-3), Asio (Boost licence), inja (MIT), nlohmann/json (MIT), SQLite (public domain), GoogleTest (BSD-3), Chart.js 4.4.1 (MIT), Inter font (SIL OFL), Lucide icons (ISC). Campus geometry © OpenStreetMap contributors (ODbL).

## Hosting online (free, Render)

The repository includes a `Dockerfile` and `render.yaml`, so it deploys to any Docker host.

1. Push this folder to a GitHub repository.
2. Sign in at https://render.com with GitHub, choose **New > Blueprint**, and pick the repository.
3. Render builds the C++ server and gives a public link such as `https://campuspulse.onrender.com`.

On the free plan the app sleeps after 15 minutes without visitors (the first visit then takes about a minute),
and the demo database is re-seeded whenever the service restarts.
