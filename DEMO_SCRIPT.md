# CampusPulse live demo script (about 9 minutes)

**Before you start:** run `bin\CampusPulse.exe --reset` (or `./build/CampusPulse --reset`) so the data is fresh, then start it with `run.bat`, open http://127.0.0.1:5000 in a full-screen browser, and keep a second browser window (or a private window) ready so two roles can be logged in at once.

**Speakers:** MA = Muhammad Abdullah Ali (data structures and back end), AF = Abdullah Faheem Qasim (database, pages and dashboard). Swap as you prefer.

---

### 1. The problem (30 s) · AF · login page

> “Students see broken lights, leaks and Wi-Fi failures every day, but there is no single place to report them and no way to know whether anyone is fixing them. CampusPulse gives every problem an owner, a priority and a deadline.”

**DSA on screen the whole time:** the **DSA** switch in the top bar is on by default, so each panel is labelled with its data structure. After every action, open the **DSA Inspector** (bottom left; it opens by itself after Submit, Take next and Undo) and read one or two lines aloud: *“HashMap lookup, O(1), no duplicate here; Dijkstra over 27 places found the Electrical team 195 m away; MaxHeap push, O(log n).”* Keep the `run.bat` window visible on a second screen: it prints the same trace from the C++ server. The **DSA Map** page (`/dsa`) is the summary slide: every structure, its complexity and where it is used.

### 2. A student reports a problem (2 min) · AF · Student portal, sign in as **Faheem**

1. Click **Report an issue**.
2. Pick **Power Outage**.
3. In “Where is it?” type `audi`. Say: *“This autocomplete is our Trie: the cost depends only on what I type, not on how many places exist.”* Choose **Auditorium · Stage**.
4. Show the **Live routing preview**: *“Dijkstra on the campus graph picked the nearest Electrical team by walking distance.”* Point at the other team's longer distance.
5. Choose **Critical** and point at the **priority score** card updating: `P = 10S + 3R + H/2 + 5C`.
6. Type a description and submit. Show the ticket number and the 4-hour deadline.
7. Now go back to **Report an issue**, choose **Water Leak**, type `lab 3`, choose **Engineering Labs · Lab 3**. A purple banner appears: *“Already reported by 5 students. Our hash map found the open ticket in O(1), so this report is merged as a ‘me too’ and raises its priority instead of creating a duplicate.”*

### 3. Office staff handle the work (1.5 min) · MA · second window, Admin portal, sign in as **Electrical**

1. The **Work Queue** is ordered by a max-heap. Find Faheem's new ticket: it was inserted at the position its priority deserves, not at the end.
2. Point at **Your heap, live**: *“The array is the heap. Parent is always ≥ its children; children of index i are at 2i+1 and 2i+2.”*
3. Click **Take the most urgent ticket**: it assigns whatever is at the top of the heap (rank #1).
4. Click **Undo**: *“Every status change is pushed onto a stack, so undo always reverses the last change first.”*
5. On Faheem's ticket click **Assign**, then **Start**, then **Resolve**. It leaves the heap, and in Faheem's window a notification toast appears (delivered through our FIFO queue).

### 4. The student closes the loop (30 s) · AF · Faheem's window

Open the bell or **My Tickets** → the resolved ticket → **Confirm & rate** (or reopen). Scroll to the **Timeline**: *“Each event is a node in a doubly linked list.”*

### 5. Senior faculty oversight (1.5 min) · MA · Admin portal, sign in as **Dr. Imran Haider** (`monitor`)

1. Walk through the KPIs and the **Campus health** gauge (*“one score out of 100 from SLA compliance, overdue share and ratings”*), then the **heatmap** (*“when problems get reported: weekday by time of day, counted with a hash map”*), the trend chart and **Problem hotspots** (*“a hash map counts reports per building and a size-5 min-heap keeps the top five”*).
2. In the **Demo time machine** click **+6 hours**. A red toast reports which tickets were escalated. *“A background job checks only the top of the deadline min-heap, so its cost depends on how many tickets are overdue, not on the total.”*
3. Click **+1 day** to push some tickets to **level 3**; they appear in the Escalations table and the bell.
4. Click **Monthly report (CSV)** to show the export. Keep the clock moved forward for the next step.
5. **Rector oversight.** Log in as **Office of the Rector** (`rector`). *“A third missed deadline puts the ticket on the Rector's own desk. This page shows which department is late and by how long, and a fix only counts once the student confirms it.”* Point to the department table, the **Longest delays** list, and click **Remind** on the worst office. Sign in to the Admin portal as `maintenance` to show the **24-hour alarm** (flashing bar and siren; click anywhere once so the browser allows sound) and press **Acknowledge**, then show the reminder banner and the bell. Then, as the monitor, click **Real time** to reset the clock.
6. Optional: use the theme button in the header to switch between the dark and light themes.

### 6. Campus Guide on the real NUTECH map (1 min) · AF

1. Open **Campus Guide**: *“This is our actual campus on IJP Road. The roads and grounds come from OpenStreetMap.”* The map glides into the academic area.
2. Type `reading` in the search: the Trie finds **Library · Reading Hall**. Press Enter to open the place card (hours, facilities, open issues).
3. Click **Directions here**. Dijkstra draws the walk from the Main Gate, a walker follows it and the steps light up (*continue straight*, *bear left*). Point at **On your way**: open leak or power tickets on the route are shown as warnings.
4. Click the **Health** chip to filter, then press **Ctrl + K**, type `medical` and choose *Directions to Medical Centre*.

### 7. Live Campus Map (30 s) · AF

Open **Live Campus Map**. Pulsing red pins are critical or overdue. Choose a building and an office and click **Animate shortest path**: Dijkstra settles nodes one by one and draws the route.

### 8. DSA Lab (1.5 min) · MA

1. **Priority Max-Heap**: click **Load live office heap**, type `70`, click **push** and narrate the compares and swaps; then **popMax**.
2. **Dijkstra Routing**: Hostel B + Maintenance, press **Play**. Watch the distance table fill in.
3. **Hash Map**: `get(CP-1042)` shows hash → bucket → chain.
4. **Benchmarks**: click **Run benchmark**. *“At 20,000 tickets our heap and hash map are many times faster than plain lists, which confirms the complexity analysis in our proposal.”*

### 9. Close (15 s)

> “CampusPulse is a working system: a C++17 back end with the Crow web server and SQLite, nine data structures written from scratch, a real map of our campus, 18 automated GoogleTest tests. Thank you.”

---

**If something goes wrong:** close the server window and run `bin\CampusPulse.exe --reset`. If port 5000 is busy, run `set PORT=5050` and then `run.bat` (Windows), or `PORT=5050 ./build/CampusPulse`, and open that port instead.
