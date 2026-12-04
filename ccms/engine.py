"""CCMS core engine.

SQLite is the permanent store (source of truth). On start-up every ticket is
loaded into the hand-written in-memory structures below, so the system
recovers fully after a restart:

  tickets        HashMap      ticket id -> Ticket                     O(1)
  open_index     HashMap      (building, spot, category) -> id        duplicate merge
  category_office HashMap     category -> office                       routing
  office_heaps   HashMap      office -> MaxHeap (priority queue)      urgency
  deadline_heap  MinHeap      (deadline, id), lazy deletion           SLA / escalation
  graph          Graph        campus walkways + Dijkstra              nearest team
  trie           Trie         locations and categories                autocomplete
  keywords       HashMap      word -> HashMap(id -> True)             keyword search
  timelines      HashMap      id -> DoublyLinkedList of events        status history
  undo_stacks    HashMap      staff id -> Stack                       undo
  notifications  Queue        FIFO alert delivery
  by_created     list         merge-sorted by time; binary search     date ranges, trends
"""
import json
import re
import sqlite3
import threading
import time

from . import campus as C
from .dsa import (HashMap, MaxHeap, MinHeap, top_k, Graph, Trie, Queue, Stack,
                  DoublyLinkedList, merge_sort, lower_bound, range_search)

SCHEMA = """
CREATE TABLE IF NOT EXISTS users(
  id INTEGER PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL,
  name TEXT NOT NULL, role TEXT NOT NULL CHECK(role IN ('student','staff','monitor')),
  office TEXT, reg_no TEXT, title TEXT);
CREATE TABLE IF NOT EXISTS tickets(
  id TEXT PRIMARY KEY, num INTEGER UNIQUE, category TEXT NOT NULL, building TEXT NOT NULL,
  spot TEXT NOT NULL, severity INTEGER NOT NULL, description TEXT NOT NULL, status TEXT NOT NULL,
  office TEXT NOT NULL, team TEXT, team_distance INTEGER, route TEXT, level INTEGER NOT NULL DEFAULT 1,
  created_at REAL NOT NULL, due_at REAL NOT NULL, deadline REAL NOT NULL, updated_at REAL,
  resolved_at REAL, closed_at REAL, reporter_id INTEGER REFERENCES users(id), anonymous INTEGER DEFAULT 0,
  report_count INTEGER DEFAULT 1, assigned_to INTEGER REFERENCES users(id), rating INTEGER, feedback TEXT);
CREATE TABLE IF NOT EXISTS reports(
  id INTEGER PRIMARY KEY, ticket_id TEXT REFERENCES tickets(id), user_id INTEGER REFERENCES users(id),
  anonymous INTEGER DEFAULT 0, note TEXT, created_at REAL NOT NULL);
CREATE TABLE IF NOT EXISTS history(
  id INTEGER PRIMARY KEY, ticket_id TEXT REFERENCES tickets(id), kind TEXT NOT NULL, status TEXT,
  note TEXT, actor_id INTEGER, actor_name TEXT, created_at REAL NOT NULL);
CREATE TABLE IF NOT EXISTS notifications(
  id INTEGER PRIMARY KEY, recipient_kind TEXT NOT NULL, recipient TEXT NOT NULL, ticket_id TEXT,
  message TEXT NOT NULL, level TEXT DEFAULT 'info', created_at REAL NOT NULL, read INTEGER DEFAULT 0);
CREATE TABLE IF NOT EXISTS settings(key TEXT PRIMARY KEY, value TEXT);
CREATE INDEX IF NOT EXISTS ix_hist_ticket ON history(ticket_id);
CREATE INDEX IF NOT EXISTS ix_notif ON notifications(recipient_kind, recipient);
"""

TRANSITIONS = {
    "Open": ("Assigned", "In Progress", "Resolved"),
    "Reopened": ("Assigned", "In Progress", "Resolved"),
    "Assigned": ("In Progress", "Resolved"),
    "In Progress": ("Resolved",),
}

STOPWORDS = {"the", "and", "for", "with", "not", "are", "was", "has", "have", "from", "this", "that", "its",
             "into", "our", "all", "but", "near", "very", "there", "since", "been", "being", "also", "any"}


class EngineError(Exception):
    pass


class Ticket:
    FIELDS = ("id", "num", "category", "building", "spot", "severity", "description", "status", "office",
              "team", "team_distance", "route", "level", "created_at", "due_at", "deadline", "updated_at",
              "resolved_at", "closed_at", "reporter_id", "anonymous", "report_count", "assigned_to",
              "rating", "feedback")

    def __init__(self, **kw):
        for f in self.FIELDS:
            setattr(self, f, kw.get(f))
        self.priority = 0.0

    @property
    def is_open(self):
        return self.status in C.OPEN_STATES

    @property
    def location(self):
        return C.location_label(self.building, self.spot)

    @property
    def dup_key(self):
        return (self.building, self.spot, self.category)


class Engine:
    def __init__(self, db_path):
        self.lock = threading.RLock()
        self.db = sqlite3.connect(db_path, check_same_thread=False)
        self.db.row_factory = sqlite3.Row
        self.db.execute("PRAGMA foreign_keys = ON")
        self.db.executescript(SCHEMA)
        self.db.commit()
        self._build_static()
        self.load()

    # ------------------------------------------------------------------
    # clock (a time offset lets the demo "fast-forward" to show escalation)
    # ------------------------------------------------------------------
    def now(self):
        return time.time() + self.offset

    def _setting(self, key, default=None):
        row = self.db.execute("SELECT value FROM settings WHERE key=?", (key,)).fetchone()
        return row["value"] if row else default

    def _set_setting(self, key, value):
        self.db.execute("INSERT INTO settings(key,value) VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value",
                        (key, str(value)))
        self.db.commit()

    def time_warp(self, hours):
        with self.lock:
            self.offset += hours * 3600
            self._set_setting("clock_offset", self.offset)
            self.refresh_priorities(force=True)
            escalated = self.sla_check()
            self.dispatch()
            return {"offset_hours": round(self.offset / 3600, 2), "escalated": escalated}

    # ------------------------------------------------------------------
    # static structures: graph, trie, category -> office map
    # ------------------------------------------------------------------
    def _build_static(self):
        self.graph = Graph()
        for u, v in C.WALKWAYS:
            self.graph.add_edge(u, v, C.walk_distance(u, v))
        self.category_office = HashMap()
        for key, (_, office, _, _) in C.CATEGORIES.items():
            self.category_office.put(key, office)
        self.office_teams = HashMap()
        for tid, (_, _, _, office) in C.TEAM_BASES.items():
            lst = self.office_teams.get(office)
            if lst is None:
                lst = []
                self.office_teams.put(office, lst)
            lst.append(tid)
        self.trie = Trie()
        self.location_lookup = HashMap()   # display label -> (building, spot)
        for bid, spot, label in C.all_locations():
            self.trie.insert(label)
            self.location_lookup.put(label, (bid, spot))

    # ------------------------------------------------------------------
    # load everything from the database into memory
    # ------------------------------------------------------------------
    def load(self):
        with self.lock:
            self.offset = float(self._setting("clock_offset", 0) or 0)
            self.tickets = HashMap(64)
            self.open_index = HashMap(64)
            self.keywords = HashMap(256)
            self.timelines = HashMap(64)
            self.undo_stacks = HashMap()
            self.notifications = Queue()
            self.deadline_heap = MinHeap()
            self.office_heaps = HashMap()
            for o in C.OFFICES:
                self.office_heaps.put(o, MaxHeap())
            self.reporters = HashMap(64)   # ticket id -> HashMap(user_id -> True)

            rows = self.db.execute("SELECT * FROM tickets ORDER BY num").fetchall()
            for r in rows:
                t = Ticket(**dict(r))
                self.tickets.put(t.id, t)
                self.timelines.put(t.id, DoublyLinkedList())
                self.reporters.put(t.id, HashMap(4))
                self._index_keywords(t)
            for h in self.db.execute("SELECT * FROM history ORDER BY created_at, id"):
                tl = self.timelines.get(h["ticket_id"])
                if tl is not None:
                    tl.append(dict(h))
            for r in self.db.execute("SELECT ticket_id, user_id FROM reports"):
                m = self.reporters.get(r["ticket_id"])
                if m is not None:
                    m.put(r["user_id"], True)

            now = self.now()
            per_office = HashMap()
            for t in self.tickets.values():
                if t.is_open:
                    self.open_index.put(t.dup_key, t.id)
                    self.deadline_heap.push(t.deadline, t.id)
                    t.priority = self.priority(t, now)
                    lst = per_office.get(t.office)
                    if lst is None:
                        lst = []
                        per_office.put(t.office, lst)
                    lst.append((t.id, t.priority))
            for office in C.OFFICES:     # bottom-up O(n) heap construction
                self.office_heaps.get(office).build(per_office.get(office, []))
            self.by_created = merge_sort(list(self.tickets.values()), key=lambda t: t.created_at)
            self.last_rebuild = now
            self.next_num = (max([t.num for t in self.tickets.values()]) + 1) if len(self.tickets) else 1001

    # ------------------------------------------------------------------
    # helpers
    # ------------------------------------------------------------------
    def priority(self, t, now=None):
        """P = 10*S + 3*min(R,10) + min(H,48)/2 + 5*C  (Section 7.3 of the proposal)."""
        now = now or self.now()
        hours = max(0.0, (now - t.created_at) / 3600)
        crit = 1 if C.BUILDINGS[t.building][3] else 0
        return round(10 * t.severity + 3 * min(t.report_count, 10) + min(hours, 48) / 2 + 5 * crit, 1)

    @staticmethod
    def _words(text):
        text = re.sub(r"(?<=[a-z0-9])-(?=[a-z0-9])", "", text.lower())     # "Wi-Fi" -> "wifi"
        return [w for w in re.findall(r"[a-z0-9]+", text) if len(w) >= 3 and w not in STOPWORDS]

    def _index_keywords(self, t):
        text = " ".join([t.id, t.description, t.location, C.CATEGORIES[t.category][0], t.office])
        for w in self._words(text):
            s = self.keywords.get(w)
            if s is None:
                s = HashMap(8)
                self.keywords.put(w, s)
            s.put(t.id, True)

    def _save(self, t):
        cols = [f for f in Ticket.FIELDS if f != "id"]
        self.db.execute(f"UPDATE tickets SET {', '.join(c + '=?' for c in cols)} WHERE id=?",
                        [getattr(t, c) for c in cols] + [t.id])

    def _history(self, t, kind, status, note, actor=None, at=None):
        at = at or self.now()
        actor_id = actor["id"] if actor else None
        actor_name = actor["name"] if actor else "System"
        cur = self.db.execute(
            "INSERT INTO history(ticket_id,kind,status,note,actor_id,actor_name,created_at) VALUES(?,?,?,?,?,?,?)",
            (t.id, kind, status, note, actor_id, actor_name, at))
        entry = {"id": cur.lastrowid, "ticket_id": t.id, "kind": kind, "status": status, "note": note,
                 "actor_id": actor_id, "actor_name": actor_name, "created_at": at}
        self.timelines.get(t.id).append(entry)
        return entry

    def notify(self, kind, to, ticket_id, message, level="info"):
        """Enqueue an alert; delivered in FIFO order by dispatch()."""
        self.notifications.enqueue({"kind": kind, "to": str(to), "ticket": ticket_id, "msg": message,
                                    "level": level, "at": self.now()})

    def dispatch(self):
        with self.lock:
            n = 0
            while len(self.notifications):
                m = self.notifications.dequeue()
                self.db.execute("INSERT INTO notifications(recipient_kind,recipient,ticket_id,message,level,created_at)"
                                " VALUES(?,?,?,?,?,?)", (m["kind"], m["to"], m["ticket"], m["msg"], m["level"], m["at"]))
                n += 1
            if n:
                self.db.commit()
            return n

    def route(self, building, office, record=False):
        return self.graph.nearest(building, self.office_teams.get(office, []), record)

    def _heap_add(self, t):
        t.priority = self.priority(t)
        self.office_heaps.get(t.office).push(t.id, t.priority)

    def _reporter_names(self, t):
        rows = self.db.execute("SELECT u.name, r.anonymous FROM reports r JOIN users u ON u.id=r.user_id "
                               "WHERE r.ticket_id=? ORDER BY r.created_at", (t.id,)).fetchall()
        return [(r["name"], bool(r["anonymous"])) for r in rows]

    def get(self, ticket_id):
        t = self.tickets.get(ticket_id)
        if t is None:
            raise EngineError("Ticket not found")
        return t

    # ------------------------------------------------------------------
    # 1. submit a report (Listing 1 of the proposal)
    # ------------------------------------------------------------------
    def check_duplicate(self, building, spot, category):
        tid = self.open_index.get((building, spot, category))
        if tid is None:
            return None
        t = self.tickets.get(tid)
        return {"id": t.id, "reports": t.report_count, "status": t.status}

    def submit(self, user, category, building, spot, severity, description, anonymous=False, at=None):
        with self.lock:
            if category not in C.CATEGORIES:
                raise EngineError("Unknown category")
            if building not in C.BUILDINGS or spot not in C.BUILDINGS[building][4]:
                raise EngineError("Unknown location")
            severity = int(severity)
            if severity not in C.SEVERITY:
                raise EngineError("Invalid severity")
            description = (description or "").strip()
            if len(description) < 10:
                raise EngineError("Please describe the problem in at least 10 characters")
            if len(description) > 1000:
                raise EngineError("Description is too long (max 1000 characters)")
            now = at or self.now()

            key = (building, spot, category)
            existing = self.open_index.get(key)                    # hash map, O(1)
            if existing is not None:
                return self.me_too(user, existing, description, anonymous, at=now)

            tid = f"CC-{self.next_num}"
            office = self.category_office.get(category)            # hash map, O(1)
            r = self.route(building, office)                       # Dijkstra
            sla = C.SLA_HOURS[severity] * 3600
            t = Ticket(id=tid, num=self.next_num, category=category, building=building, spot=spot,
                       severity=severity, description=description, status="Open", office=office,
                       team=r["target"], team_distance=int(r["distance"]), route=json.dumps(r["path"]),
                       level=1, created_at=now, due_at=now + sla, deadline=now + sla, updated_at=now,
                       reporter_id=user["id"], anonymous=1 if anonymous else 0, report_count=1)
            self.next_num += 1
            cols = list(Ticket.FIELDS)
            self.db.execute(f"INSERT INTO tickets({','.join(cols)}) VALUES({','.join('?' * len(cols))})",
                            [getattr(t, c) for c in cols])
            self.db.execute("INSERT INTO reports(ticket_id,user_id,anonymous,note,created_at) VALUES(?,?,?,?,?)",
                            (tid, user["id"], t.anonymous, description, now))
            self.tickets.put(tid, t)                               # hash map store
            self.open_index.put(key, tid)                          # duplicate index
            self.timelines.put(tid, DoublyLinkedList())
            self.reporters.put(tid, HashMap(4))
            self.reporters.get(tid).put(user["id"], True)
            self._index_keywords(t)
            self._heap_add(t)                                      # max-heap, O(log n)
            self.deadline_heap.push(t.deadline, tid)               # min-heap, O(log n)
            self.by_created.append(t)                              # newest is always last: stays sorted
            team = C.node_name(t.team)
            who = "Anonymous student" if anonymous else user["name"]
            self._history(t, "created", "Open", f"Reported by {who}", user, at=now)
            self._history(t, "routed", "Open",
                          f"Routed to {office} · {team} ({t.team_distance} m away). Due in {C.SLA_HOURS[severity]} h.",
                          None, at=now)
            self.notify("office", office, tid, f"New {C.SEVERITY[severity].lower()} ticket {tid}: "
                        f"{C.CATEGORIES[category][0]} at {t.location}", "danger" if severity == 4 else "info")
            self.notify("user", user["id"], tid, f"Ticket {tid} created and sent to {office} ({team}).", "success")
            self.db.commit()
            return {"id": tid, "merged": False, "office": office, "team": team,
                    "distance": t.team_distance, "priority": t.priority, "due_hours": C.SLA_HOURS[severity]}

    def me_too(self, user, ticket_id, note=None, anonymous=False, at=None):
        with self.lock:
            t = self.get(ticket_id)
            if not t.is_open:
                raise EngineError("This ticket is no longer open")
            now = at or self.now()
            reps = self.reporters.get(t.id)
            if reps.contains(user["id"]):
                return {"id": t.id, "merged": True, "already": True, "reports": t.report_count}
            reps.put(user["id"], True)
            t.report_count += 1
            t.updated_at = now
            self.db.execute("INSERT INTO reports(ticket_id,user_id,anonymous,note,created_at) VALUES(?,?,?,?,?)",
                            (t.id, user["id"], 1 if anonymous else 0, note, now))
            old = t.priority
            t.priority = self.priority(t, now)
            self.office_heaps.get(t.office).update_key(t.id, t.priority)   # O(log n) via position map
            self._history(t, "merged", t.status,
                          f"Duplicate report merged (now {t.report_count} students). Priority {old} → {t.priority}",
                          None, at=now)
            self._save(t)
            if t.report_count in (3, 5, 10):
                self.notify("office", t.office, t.id, f"{t.id} has now been reported by {t.report_count} students.", "warn")
            self.notify("user", user["id"], t.id,
                        f"Your report was merged into {t.id} ({t.report_count} students reported it).", "success")
            self.db.commit()
            return {"id": t.id, "merged": True, "already": False, "reports": t.report_count,
                    "office": t.office, "team": C.node_name(t.team), "distance": t.team_distance,
                    "priority": t.priority}

    # ------------------------------------------------------------------
    # 2. office staff: queue, status updates, undo
    # ------------------------------------------------------------------
    def queue_for(self, office):
        heap = self.office_heaps.get(office)
        return [self.tickets.get(tid) for tid, _ in heap.ordered()]

    def take_next(self, staff):
        with self.lock:
            for t in self.queue_for(staff["office"]):
                if t.status in ("Open", "Reopened"):
                    self.update_status(staff, t.id, "Assigned", "Picked from the top of the priority queue")
                    return t.id
            raise EngineError("No unassigned tickets in your queue")

    def update_status(self, staff, ticket_id, new_status, note=None):
        with self.lock:
            t = self.get(ticket_id)
            if staff["role"] == "staff" and t.office != staff["office"]:
                raise EngineError("This ticket belongs to another office")
            if new_status not in TRANSITIONS.get(t.status, ()):
                raise EngineError(f"Cannot change status from {t.status} to {new_status}")
            now = self.now()
            snapshot = {"id": t.id, "status": t.status, "assigned_to": t.assigned_to,
                        "resolved_at": t.resolved_at}
            t.status = new_status
            t.updated_at = now
            if new_status == "Assigned":
                t.assigned_to = staff["id"]
            if new_status == "Resolved":
                t.resolved_at = now
                self.office_heaps.get(t.office).remove(t.id)          # leaves the work queue
                if self.open_index.get(t.dup_key) == t.id:
                    self.open_index.remove(t.dup_key)
                self.notify("user", t.reporter_id, t.id,
                            f"{t.id} was marked resolved. Please confirm the fix or reopen it.", "success")
                for uid in self.reporters.get(t.id).keys():
                    if uid != t.reporter_id:
                        self.notify("user", uid, t.id, f"{t.id}, which you also reported, was resolved.", "success")
            entry = self._history(t, "status", new_status, note or f"Status changed to {new_status}", staff, at=now)
            snapshot["history_id"] = entry["id"]
            stack = self.undo_stacks.get(staff["id"])
            if stack is None:
                stack = Stack(limit=20)
                self.undo_stacks.put(staff["id"], stack)
            stack.push(snapshot)                                   # undo stack, O(1)
            self._save(t)
            self.db.commit()
            return t

    def undo(self, staff):
        with self.lock:
            stack = self.undo_stacks.get(staff["id"])
            if stack is None or not len(stack):
                raise EngineError("Nothing to undo")
            snap = stack.pop()                                     # last change undone first
            t = self.get(snap["id"])
            if t.status in ("Closed",):
                raise EngineError("The student has already closed this ticket")
            was_closed_out = not t.is_open
            t.status = snap["status"]
            t.assigned_to = snap["assigned_to"]
            t.resolved_at = snap["resolved_at"]
            t.updated_at = self.now()
            if was_closed_out and t.is_open:                         # back into the work queue
                self._heap_add(t)
                if not self.open_index.contains(t.dup_key):
                    self.open_index.put(t.dup_key, t.id)
                self.deadline_heap.push(t.deadline, t.id)
            self._history(t, "undo", t.status, f"Undo: status reverted to {t.status}", staff)
            self._save(t)
            self.db.commit()
            return t

    def undo_depth(self, staff_id):
        s = self.undo_stacks.get(staff_id)
        return s.to_list() if s else []

    # ------------------------------------------------------------------
    # 3. students: confirm / reopen / rate
    # ------------------------------------------------------------------
    def confirm(self, user, ticket_id, rating, feedback=""):
        with self.lock:
            t = self.get(ticket_id)
            if not self.reporters.get(t.id).contains(user["id"]):
                raise EngineError("Only a student who reported this ticket can confirm it")
            if t.status != "Resolved":
                raise EngineError("Only resolved tickets can be confirmed")
            rating = int(rating)
            if not 1 <= rating <= 5:
                raise EngineError("Rating must be 1 to 5")
            t.status, t.rating, t.feedback = "Closed", rating, (feedback or "").strip()[:500]
            t.closed_at = t.updated_at = self.now()
            self._history(t, "closed", "Closed", f"Fix confirmed by student · rated {rating}/5"
                          + (f" · “{t.feedback}”" if t.feedback else ""), user)
            self.notify("office", t.office, t.id, f"{t.id} confirmed fixed · rated {rating}/5", "success")
            self._save(t)
            self.db.commit()
            return t

    def reopen(self, user, ticket_id, reason):
        with self.lock:
            t = self.get(ticket_id)
            if not self.reporters.get(t.id).contains(user["id"]):
                raise EngineError("Only a student who reported this ticket can reopen it")
            if t.status != "Resolved":
                raise EngineError("Only resolved tickets can be reopened")
            now = self.now()
            t.status, t.resolved_at, t.updated_at = "Reopened", None, now
            t.deadline = t.due_at = now + C.SLA_HOURS[t.severity] * 3600
            self._heap_add(t)
            self.deadline_heap.push(t.deadline, t.id)
            if not self.open_index.contains(t.dup_key):
                self.open_index.put(t.dup_key, t.id)
            self._history(t, "reopened", "Reopened", f"Reopened by student: {(reason or 'not fixed').strip()[:300]}", user)
            self.notify("office", t.office, t.id, f"{t.id} was REOPENED by the student.", "danger")
            self._save(t)
            self.db.commit()
            return t

    # ------------------------------------------------------------------
    # 4. faculty monitor: escalate, reassign
    # ------------------------------------------------------------------
    def escalate(self, monitor, ticket_id, note=None):
        with self.lock:
            t = self.get(ticket_id)
            if not t.is_open:
                raise EngineError("Ticket is not open")
            if t.level >= 3:
                raise EngineError("Already at the highest level")
            t.level += 1
            self._history(t, "escalated", t.status, f"Manually escalated to level {t.level} "
                          f"({C.LEVELS[t.level]})" + (f": {note}" if note else ""), monitor)
            self.notify("office", t.office, t.id, f"{t.id} escalated to {C.LEVELS[t.level]} by faculty monitor.", "danger")
            self._save(t)
            self.db.commit()
            return t

    def reassign(self, monitor, ticket_id, office):
        with self.lock:
            t = self.get(ticket_id)
            if office not in C.OFFICES:
                raise EngineError("Unknown office")
            if office == t.office:
                raise EngineError("Ticket is already with this office")
            if t.is_open:
                self.office_heaps.get(t.office).remove(t.id)
            old = t.office
            t.office = office
            r = self.route(t.building, office)
            t.team, t.team_distance, t.route = r["target"], int(r["distance"]), json.dumps(r["path"])
            t.assigned_to = None
            if t.is_open:
                if t.status == "Assigned":
                    t.status = "Open"
                self._heap_add(t)
            self._history(t, "reassigned", t.status, f"Reassigned from {old} to {office} · "
                          f"{C.node_name(t.team)} ({t.team_distance} m)", monitor)
            self.notify("office", office, t.id, f"{t.id} was reassigned to your office by the faculty monitor.", "warn")
            self._save(t)
            self.db.commit()
            return t

    # ------------------------------------------------------------------
    # 5. background jobs: SLA escalation (Listing 2) and hourly refresh
    # ------------------------------------------------------------------
    def sla_check(self):
        with self.lock:
            now, escalated = self.now(), []
            while not self.deadline_heap.is_empty() and self.deadline_heap.peek()[0] <= now:
                d, tid = self.deadline_heap.pop()
                t = self.tickets.get(tid)
                if t is None or not t.is_open or t.deadline != d:      # lazy deletion
                    continue
                t.deadline = now + C.SLA_HOURS[t.severity] * 3600
                self.deadline_heap.push(t.deadline, tid)
                if t.level >= 3:
                    self._save(t)
                    continue
                t.level += 1
                hrs = round((now - t.due_at) / 3600, 1)
                self._history(t, "escalated", t.status, f"Deadline missed by {hrs} h → escalated to level {t.level} "
                              f"({C.LEVELS[t.level]})", None)
                if t.level == 2:
                    self.notify("office", t.office, tid, f"OVERDUE: {tid} escalated to Head of {t.office}.", "danger")
                else:
                    self.notify("role", "monitor", tid, f"LEVEL 3: {tid} ({C.CATEGORIES[t.category][0]}, {t.location}) "
                                f"is still unresolved.", "danger")
                self._save(t)
                escalated.append(tid)
            if escalated:
                self.db.commit()
            return escalated

    def refresh_priorities(self, force=False):
        """Waiting time raises priority, so rebuild each office heap (O(n) bottom-up)."""
        with self.lock:
            now = self.now()
            if not force and now - self.last_rebuild < 3600:
                return False
            per_office = HashMap()
            for t in self.tickets.values():
                if t.is_open:
                    t.priority = self.priority(t, now)
                    lst = per_office.get(t.office)
                    if lst is None:
                        lst = []
                        per_office.put(t.office, lst)
                    lst.append((t.id, t.priority))
            for o in C.OFFICES:
                self.office_heaps.get(o).build(per_office.get(o, []))
            self.last_rebuild = now
            return True

    def tick(self):
        self.refresh_priorities()
        self.sla_check()
        self.dispatch()

    # ------------------------------------------------------------------
    # 6. search, analytics
    # ------------------------------------------------------------------
    def search(self, q="", status="", category="", office="", building="", date_from=None, date_to=None,
               sort="priority", desc=True, mine_user=None, limit=500):
        with self.lock:
            q = (q or "").strip()
            pool = None
            if q:
                direct = self.tickets.get(q.upper())
                if direct is not None:
                    pool = [direct]
                else:
                    ids = None
                    for w in self._words(q):
                        s = self.keywords.get(w)
                        found = HashMap()
                        if s is not None:
                            for k in s.keys():
                                found.put(k, True)
                        else:  # prefix fallback for partially typed words
                            for word, ids_map in self.keywords.items():
                                if word.startswith(w):
                                    for k in ids_map.keys():
                                        found.put(k, True)
                        if ids is None:
                            ids = found
                        else:
                            inter = HashMap()
                            for k in ids.keys():
                                if found.contains(k):
                                    inter.put(k, True)
                            ids = inter
                    pool = [self.tickets.get(k) for k in ids.keys()] if ids else []
            if pool is None:
                if date_from is not None or date_to is not None:   # binary search on time-sorted list
                    lo = date_from if date_from is not None else float("-inf")
                    hi = date_to if date_to is not None else float("inf")
                    pool = range_search(self.by_created, lo, hi, key=lambda t: t.created_at)
                else:
                    pool = list(self.by_created)
            out = []
            for t in pool:
                if status == "open" and not t.is_open:
                    continue
                if status == "overdue" and not (t.is_open and self.now() > t.due_at):
                    continue
                if status and status not in ("open", "overdue") and t.status != status:
                    continue
                if category and t.category != category:
                    continue
                if office and t.office != office:
                    continue
                if building and t.building != building:
                    continue
                if date_from is not None and t.created_at < date_from:
                    continue
                if date_to is not None and t.created_at > date_to:
                    continue
                if mine_user is not None and not self.reporters.get(t.id).contains(mine_user):
                    continue
                if t.is_open:
                    t.priority = self.priority(t)
                out.append(t)
            keyf = {"priority": lambda t: t.priority if t.is_open else -1,
                    "created": lambda t: t.created_at, "severity": lambda t: (t.severity, t.created_at),
                    "reports": lambda t: t.report_count, "due": lambda t: t.due_at,
                    "id": lambda t: t.num}.get(sort, lambda t: t.created_at)
            return merge_sort(out, key=keyf, reverse=desc)[:limit]

    def dashboard(self):
        with self.lock:
            now = self.now()
            day = 86400
            all_t = list(self.tickets.values())
            open_t = [t for t in all_t if t.is_open]
            overdue = [t for t in open_t if now > t.due_at]
            resolved = [t for t in all_t if t.resolved_at]
            res_hours = [(t.resolved_at - t.created_at) / 3600 for t in resolved]
            on_time = [t for t in resolved if t.resolved_at <= t.due_at]
            ratings = [t.rating for t in all_t if t.rating]
            merged = sum(t.report_count - 1 for t in all_t)

            # trend: created per day using two binary searches per day on by_created
            lt = time.localtime(now)
            start_today = now - (lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec)
            trend = []
            for i in range(13, -1, -1):
                lo, hi = start_today - i * day, start_today - (i - 1) * day
                a = lower_bound(self.by_created, lo, key=lambda t: t.created_at)
                b = lower_bound(self.by_created, hi, key=lambda t: t.created_at)
                res = sum(1 for t in resolved if lo <= t.resolved_at < hi)
                trend.append({"day": lo, "created": b - a, "resolved": res})

            cat_counts, office_open, office_over, bld_counts, sev_counts = HashMap(), HashMap(), HashMap(), HashMap(), HashMap()
            for t in all_t:
                cat_counts.put(t.category, cat_counts.get(t.category, 0) + 1)
                bld_counts.put(t.building, bld_counts.get(t.building, 0) + t.report_count)
            for t in open_t:
                office_open.put(t.office, office_open.get(t.office, 0) + 1)
                sev_counts.put(t.severity, sev_counts.get(t.severity, 0) + 1)
            for t in overdue:
                office_over.put(t.office, office_over.get(t.office, 0) + 1)

            hot = top_k(list(bld_counts.items()), 5)                  # min-heap of size k
            for t in open_t:
                t.priority = self.priority(t, now)
            escal = merge_sort([t for t in open_t if t.level >= 2 or now > t.due_at],
                               key=lambda t: (t.level, t.priority), reverse=True)[:8]
            urgent = merge_sort(open_t, key=lambda t: t.priority, reverse=True)[:6]
            cats = merge_sort(list(cat_counts.items()), key=lambda kv: kv[1], reverse=True)
            return {
                "now": now, "offset_hours": round(self.offset / 3600, 2),
                "kpi": {
                    "total": len(all_t), "open": len(open_t), "overdue": len(overdue),
                    "critical": sum(1 for t in open_t if t.severity == 4),
                    "resolved_7d": sum(1 for t in resolved if now - t.resolved_at <= 7 * day),
                    "avg_hours": round(sum(res_hours) / len(res_hours), 1) if res_hours else 0,
                    "sla": round(100 * len(on_time) / len(resolved)) if resolved else 100,
                    "rating": round(sum(ratings) / len(ratings), 2) if ratings else 0,
                    "ratings": len(ratings), "merged": merged,
                    "level3": sum(1 for t in open_t if t.level == 3),
                },
                "trend": trend,
                "categories": [{"key": k, "label": C.CATEGORIES[k][0], "count": v} for k, v in cats],
                "offices": [{"office": o, "open": office_open.get(o, 0), "overdue": office_over.get(o, 0)} for o in C.OFFICES],
                "severity": [{"label": C.SEVERITY[s], "count": sev_counts.get(s, 0)} for s in (4, 3, 2, 1)],
                "hotspots": [{"building": b, "name": C.BUILDINGS[b][0], "count": c} for b, c in hot],
                "escalations": [self.summary(t) for t in escal],
                "urgent": [self.summary(t) for t in urgent],
            }

    def activity(self, limit=12, office=None):
        q = ("SELECT h.*, t.office FROM history h JOIN tickets t ON t.id=h.ticket_id "
             + ("WHERE t.office=? " if office else "") + "ORDER BY h.created_at DESC, h.id DESC LIMIT ?")
        args = (office, limit) if office else (limit,)
        return [dict(r) for r in self.db.execute(q, args).fetchall()]

    # ------------------------------------------------------------------
    # serialisation
    # ------------------------------------------------------------------
    def summary(self, t, viewer=None):
        now = self.now()
        hide = bool(t.anonymous) and (viewer is None or viewer["role"] == "staff")
        reporter = None
        if t.reporter_id:
            row = self.db.execute("SELECT name FROM users WHERE id=?", (t.reporter_id,)).fetchone()
            reporter = row["name"] if row else None
        if t.anonymous and viewer is not None and viewer["role"] == "student" and viewer["id"] != t.reporter_id:
            hide = True
        return {
            "id": t.id, "num": t.num, "category": t.category, "category_label": C.CATEGORIES[t.category][0],
            "icon": C.CATEGORIES[t.category][2], "building": t.building, "building_name": C.BUILDINGS[t.building][0],
            "spot": t.spot, "location": t.location, "severity": t.severity, "severity_label": C.SEVERITY[t.severity],
            "description": t.description, "status": t.status, "office": t.office,
            "team": t.team, "team_name": C.node_name(t.team) if t.team else None, "team_distance": t.team_distance,
            "level": t.level, "level_label": C.LEVELS[t.level], "created_at": t.created_at, "due_at": t.due_at,
            "updated_at": t.updated_at, "resolved_at": t.resolved_at, "closed_at": t.closed_at,
            "overdue": t.is_open and now > t.due_at, "due_in_hours": round((t.due_at - now) / 3600, 1),
            "priority": self.priority(t, now) if t.is_open else None, "reports": t.report_count,
            "anonymous": bool(t.anonymous), "reporter": "Anonymous student" if hide else reporter,
            "rating": t.rating, "feedback": t.feedback, "is_open": t.is_open,
        }

    def detail(self, ticket_id, viewer):
        with self.lock:
            t = self.get(ticket_id)
            d = self.summary(t, viewer)
            d["route"] = json.loads(t.route or "[]")
            d["route_names"] = [C.node_name(n) for n in d["route"]]
            d["timeline"] = list(self.timelines.get(t.id))          # walk the linked list
            d["is_reporter"] = self.reporters.get(t.id).contains(viewer["id"])
            names = self._reporter_names(t)
            if viewer["role"] == "monitor":
                d["reporters"] = [n + (" (anonymous)" if a else "") for n, a in names]
            else:
                d["reporters"] = ["Anonymous student" if a else n for n, a in names]
            if t.assigned_to:
                row = self.db.execute("SELECT name FROM users WHERE id=?", (t.assigned_to,)).fetchone()
                d["assigned_name"] = row["name"] if row else None
            return d
