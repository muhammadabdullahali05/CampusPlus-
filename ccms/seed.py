"""Demo data: accounts and ~80 realistic tickets spread over the last three weeks.

All timestamps are relative to the moment of seeding, so the demo always looks
current. Run `python seed.py` (or start the app on an empty database).
"""
import json
import random
import time

from werkzeug.security import generate_password_hash

from . import campus as C

PASSWORD = "demo123"

STUDENTS = [
    ("ali", "Muhammad Abdullah Ali", "F25609048"),
    ("faheem", "Abdullah Faheem Qasim", "F25609030"),
    ("student", "Demo Student", "F25600001"),
]
EXTRA_STUDENTS = ["Ayesha Khan", "Hamza Tariq", "Fatima Noor", "Bilal Ahmed", "Zainab Raza", "Usman Ghani",
                  "Hira Siddiqui", "Saad Malik", "Mahnoor Iqbal", "Ali Hassan", "Areeba Shah", "Taha Qureshi",
                  "Maryam Javed", "Daniyal Butt", "Iqra Aslam", "Omer Farooq", "Sana Rauf", "Haris Mehmood",
                  "Laiba Anwar", "Fahad Akram", "Noor Fatima", "Rehan Zafar", "Amna Yousaf", "Shayan Ali"]
STAFF = [
    ("maintenance", "Engr. Usman Saeed", "Maintenance", "Maintenance Supervisor"),
    ("electrical", "Engr. Kamran Akhtar", "Electrical", "Electrical In-charge"),
    ("it", "Mr. Adeel Raza", "IT Services", "IT Support Lead"),
    ("housekeeping", "Mr. Nadeem Abbas", "Housekeeping", "Housekeeping Supervisor"),
    ("security", "Mr. Tariq Mehmood", "Security", "Chief Security Officer"),
    ("hostel", "Ms. Rabia Hameed", "Hostel Administration", "Hostel Warden"),
]
MONITORS = [("monitor", "Dr. Imran Haider", "Director Facilities (Faculty Monitor)")]

TEXT = {
    "lights": ["Two tube lights are fused and the area is very dark after Maghrib.",
               "The bulb outside the room keeps flickering and has now stopped working.",
               "Half of the ceiling lights are not working, making it hard to read."],
    "power": ["No electricity since morning; sockets and lights are both dead.",
              "Breaker trips every time the AC is switched on, power goes off in the whole wing.",
              "Power fluctuation is damaging chargers; voltage drops every few minutes."],
    "fan_ac": ["The ceiling fan makes a loud noise and wobbles dangerously.",
               "AC is leaking water onto the floor and not cooling at all.",
               "Two fans are not working; the room is extremely hot during class."],
    "water_leak": ["Water is leaking from the ceiling near the electrical sockets. Floor is wet and slippery.",
                   "A pipe under the sink has burst and water is spreading into the corridor.",
                   "Seepage in the wall after rain; water is dripping onto the desks."],
    "plumbing": ["The washroom drain is blocked and water is overflowing.",
                 "Taps are broken and water keeps running all day.",
                 "Flush is not working in two of the cubicles."],
    "furniture": ["Several chairs have broken arms and one is completely unusable.",
                  "The desk in the front row is broken and has sharp edges.",
                  "The whiteboard stand has collapsed and is lying on the floor."],
    "building": ["The main door lock is broken so the room cannot be locked.",
                 "A window glass is cracked and may fall out.",
                 "The door hinge is loose; the door does not close properly."],
    "wifi": ["Wi-Fi is not connecting at all; the access point light is off.",
             "Internet is extremely slow, cannot open the LMS or submit assignments.",
             "Wi-Fi keeps disconnecting every few minutes during online quizzes."],
    "lab_it": ["The multimedia projector shows no display; the lecture could not continue.",
               "Five lab computers do not boot and show a disk error.",
               "The projector remote and HDMI cable are missing."],
    "cleanliness": ["The washroom has not been cleaned today and smells very bad.",
                    "Floor is very dirty with mud and wrappers after the event.",
                    "Dust and cobwebs everywhere; nobody has cleaned this area for days."],
    "waste": ["Dustbins are overflowing and garbage is spread on the floor.",
              "Food waste has been left outside and is attracting stray cats.",
              "No dustbin is available in this area; litter keeps piling up."],
    "safety": ["The emergency exit is blocked by stored furniture.",
               "Street light is off and the path is completely dark at night; feels unsafe.",
               "Unknown people were seen loitering near the area late in the evening."],
    "hostel": ["The room door lock is jammed and the cupboard hinge is broken.",
               "Mattresses in the room are torn and need replacement.",
               "Hot water is not available in the hostel since two days."],
    "mess": ["The water cooler is not cooling and the water is warm.",
             "Food served at dinner was stale; several students felt unwell.",
             "The water cooler filter has not been changed and the water tastes bad."],
}

# where each kind of problem plausibly happens (substring of the spot name)
SPOT_HINTS = {
    "plumbing": ("Washrooms", "Ablution", "Changing", "Kitchen"),
    "cleanliness": ("Washrooms", "Dining", "Corridor", "Common", "Hall", "Prayer", "Waiting", "Gate"),
    "waste": ("Dining", "Kitchen", "Corridor", "Car Park", "Ground", "Gate", "Mess", "Common"),
    "lab_it": ("Lab", "Room", "Lecture", "Digital", "Hall", "Stage", "Accounts"),
    "hostel": ("Room 110", "Room 214", "Common Room"),
    "mess": ("Mess",),
    "fan_ac": ("Room", "Lab", "Hall", "Lecture", "Office", "Clinic", "Reception", "Gym", "Dining", "Common"),
    "furniture": ("Room", "Lab", "Hall", "Lecture", "Office", "Reception", "Dining", "Common", "Waiting", "Lounge"),
    "safety": ("Gate", "Car Park", "Bike", "Ground", "Corridor", "Common", "Stage"),
    "water_leak": ("Washrooms", "Lab", "Kitchen", "Room", "Corridor", "Ablution", "Hall", "Changing"),
}

# Showcase tickets: (reporter, category, building, spot, severity, hours_ago, extra_reporters, final_state, text)
SHOWCASE = [
    ("faheem", "water_leak", "labs", "Lab 3", 4, 2.5, 4, "In Progress",
     "Water is leaking from the ceiling right above the electrical panel in Lab 3. The floor is wet and the lab is in use."),
    ("ali", "power", "hostel_b", "Room 214", 3, 30, 6, "Open",
     "No electricity in the second floor rooms of Hostel B since last night. Students cannot charge laptops before exams."),
    ("student", "wifi", "library", "Reading Hall", 3, 6, 9, "Assigned",
     "Wi-Fi in the Reading Hall is down. Nobody can access the digital library or the LMS."),
    ("faheem", "lights", "acad_a", "Corridor (1st Floor)", 1, 20, 2, "Open",
     "Bulb in the first floor corridor is broken; the corridor is dark in the evening."),
    ("ali", "fan_ac", "acad_b", "Class Room 12", 2, 52, 0, "Resolved",
     "The ceiling fan in Class Room 12 is making a loud noise and wobbling while it runs."),
    ("ali", "plumbing", "admin", "Washrooms", 2, 180, 1, "Closed",
     "The washroom drain in the Admin Block is blocked and water is overflowing onto the floor."),
    ("ali", "lab_it", "labs", "Computer Lab 2", 3, 3, 1, "Open",
     "The multimedia projector in Computer Lab 2 is not turning on; our DSA lab could not start."),
    ("student", "safety", "sports", "Cricket Ground", 3, 40, 3, "Open",
     "The flood lights near the cricket ground pathway are off and the path is completely dark at night."),
    ("faheem", "mess", "hostel_a", "Mess", 2, 90, 5, "Open",
     "The water cooler in the Hostel A mess is not cooling; students are drinking warm water."),
    ("student", "cleanliness", "cafeteria", "Dining Hall", 2, 8, 2, "Open",
     "Tables in the dining hall have not been cleaned since lunch and the floor is sticky."),
]


def _users(db):
    pw = generate_password_hash(PASSWORD)
    for u, n, r in STUDENTS:
        db.execute("INSERT INTO users(username,password_hash,name,role,reg_no) VALUES(?,?,?,?,?)", (u, pw, n, "student", r))
    for i, n in enumerate(EXTRA_STUDENTS):
        db.execute("INSERT INTO users(username,password_hash,name,role,reg_no) VALUES(?,?,?,?,?)",
                   (f"s{i + 1:02d}", pw, n, "student", f"F256{10100 + i}"))
    for u, n, o, t in STAFF:
        db.execute("INSERT INTO users(username,password_hash,name,role,office,title) VALUES(?,?,?,?,?,?)", (u, pw, n, "staff", o, t))
    for u, n, t in MONITORS:
        db.execute("INSERT INTO users(username,password_hash,name,role,title) VALUES(?,?,?,?,?)", (u, pw, n, "monitor", t))
    db.commit()


def _user(db, username):
    return dict(db.execute("SELECT * FROM users WHERE username=?", (username,)).fetchone())


def _transition(engine, t, status, at, actor):
    t.status, t.updated_at = status, at
    if status == "Assigned":
        t.assigned_to = actor["id"]
    if status in ("Resolved", "Closed"):
        t.resolved_at = t.resolved_at or at
        if engine.open_index.get(t.dup_key) == t.id:
            engine.open_index.remove(t.dup_key)
    engine._history(t, "status", status, f"Status changed to {status}", actor, at=at)


def _play(engine, rng, t, final, staff, created, now, ali_like=False):
    """Walk a ticket through its lifecycle up to `final`, with plausible times."""
    sla = C.SLA_HOURS[t.severity] * 3600
    steps = {"Open": [], "Assigned": ["Assigned"], "In Progress": ["Assigned", "In Progress"],
             "Resolved": ["Assigned", "In Progress", "Resolved"], "Closed": ["Assigned", "In Progress", "Resolved"]}[final]
    span = min(now - created - 600, sla * rng.uniform(0.3, 1.25)) if final in ("Resolved", "Closed") else (now - created) * 0.6
    at = created
    for i, s in enumerate(steps):
        at = created + span * (i + 1) / len(steps) * rng.uniform(0.85, 1.0)
        _transition(engine, t, s, at, staff)
    if final == "Closed":
        at2 = at + rng.uniform(0.1, 0.8) * min(20 * 3600, now - at)
        rep = dict(engine.db.execute("SELECT * FROM users WHERE id=?", (t.reporter_id,)).fetchone())
        t.status, t.closed_at, t.updated_at = "Closed", at2, at2
        t.rating = rng.choices([5, 4, 3, 2], weights=[45, 35, 14, 6])[0]
        t.feedback = rng.choice(["Fixed quickly, thank you!", "Good work by the team.", "Took a while but it's fixed.",
                                 "", "", "Resolved properly this time."])
        engine._history(t, "closed", "Closed", f"Fix confirmed by student · rated {t.rating}/5"
                        + (f" · “{t.feedback}”" if t.feedback else ""), rep, at=at2)
    # escalations for tickets still open past their deadline
    if t.status in C.OPEN_STATES:
        lvl_time = t.due_at
        while lvl_time <= now and t.level < 3:
            t.level += 1
            engine._history(t, "escalated", t.status, f"Deadline missed → escalated to level {t.level} ({C.LEVELS[t.level]})",
                            None, at=lvl_time)
            lvl_time += sla
        t.deadline = lvl_time if lvl_time > now else now + sla
    engine._save(t)


def seed(engine, rng_seed=7):
    db = engine.db
    if db.execute("SELECT COUNT(*) FROM users").fetchone()[0]:
        return False
    _users(db)
    rng = random.Random(rng_seed)
    now = time.time() + engine.offset
    students = [_user(db, u) for u, _, _ in STUDENTS] + [_user(db, f"s{i + 1:02d}") for i in range(len(EXTRA_STUDENTS))]
    staff = {o: _user(db, u) for u, _, o, _ in STAFF}

    plan = []
    # background tickets over the last 21 days: older ones mostly closed
    locs = list(C.all_locations())
    cats = list(C.CATEGORIES)
    weights = [9, 4, 6, 4, 7, 5, 3, 9, 6, 8, 5, 2, 3, 4]
    for _ in range(110):
        hours_ago = rng.uniform(4, 21 * 24) ** 1.0
        cat = rng.choices(cats, weights=weights)[0]
        fits = [loc for loc in locs if any(k in loc[1] for k in SPOT_HINTS.get(cat, ("",)))]
        bid, spot, _ = rng.choice(fits or locs)
        sev = rng.choices([1, 2, 3, 4], weights=[25, 42, 25, 8])[0]
        age_ratio = hours_ago / (C.SLA_HOURS[sev])
        if hours_ago > 72:
            final = "Closed"
        elif age_ratio > 1.6:
            final = rng.choices(["Closed", "Resolved", "In Progress"], weights=[70, 22, 8])[0]
        elif age_ratio > 1:
            final = rng.choices(["Closed", "Resolved", "In Progress", "Open"], weights=[40, 20, 25, 15])[0]
        else:
            final = rng.choices(["Open", "Assigned", "In Progress", "Resolved"], weights=[45, 20, 25, 10])[0]
        plan.append((rng.choice(students[3:] + students[:3]), cat, bid, spot, sev, hours_ago,
                     rng.choices([0, 0, 0, 1, 2, 3], k=1)[0], final, rng.choice(TEXT[cat]), rng.random() < 0.15))
    for who, cat, bid, spot, sev, h, extra, final, text in SHOWCASE:
        plan.append((_user(db, who), cat, bid, spot, sev, h, extra, final, text, False))
    plan.sort(key=lambda p: -p[5])                                   # oldest first -> ticket numbers in time order

    for reporter, cat, bid, spot, sev, hours_ago, extra, final, text, anon in plan:
        created = now - hours_ago * 3600
        res = engine.submit(reporter, cat, bid, spot, sev, text, anonymous=anon, at=created)
        t = engine.tickets.get(res["id"])
        if res["merged"]:
            continue
        others = rng.sample([s for s in students if s["id"] != reporter["id"]], extra)
        for i, s in enumerate(others):
            engine.me_too(s, t.id, None, False, at=created + (now - created) * (i + 1) / (extra + 2) * 0.7)
        _play(engine, rng, t, final, staff[t.office], created, now)

    # a few notifications so inboxes are not empty
    db.execute("DELETE FROM notifications")
    engine.notifications = type(engine.notifications)()
    ali = _user(db, "ali")
    for t in engine.tickets.values():
        if t.reporter_id == ali["id"] and t.status == "Resolved":
            engine.notify("user", ali["id"], t.id, f"{t.id} was marked resolved. Please confirm the fix or reopen it.", "success")
    engine.notify("role", "monitor", None, "Welcome back. Escalated tickets are listed on your dashboard.", "info")
    db.commit()
    engine.load()
    engine.dispatch()
    return True
