"""Campus Complaint Management System (CCMS) - Flask web application.

Run:  python app.py      then open http://127.0.0.1:5000
"""
import csv
import io
import os
import secrets
import sys
import threading
import time
from datetime import datetime
from functools import wraps

from flask import (Flask, Response, abort, flash, g, jsonify, redirect, render_template, request,
                   session, url_for)
from werkzeug.security import check_password_hash

from ccms import campus as C
from ccms import lab
from ccms.engine import Engine, EngineError
from ccms.seed import seed

BASE = os.path.dirname(os.path.abspath(__file__))
DB_PATH = os.environ.get("CCMS_DB", os.path.join(BASE, "instance", "ccms.db"))
os.makedirs(os.path.dirname(DB_PATH), exist_ok=True)
if __name__ == "__main__" and "--reset" in sys.argv and os.path.exists(DB_PATH):
    os.remove(DB_PATH)          # fresh demo data, timestamps relative to now
    print("Database reset.")

app = Flask(__name__)
app.config.update(
    SECRET_KEY=os.environ.get("CCMS_SECRET") or secrets.token_hex(32),
    SESSION_COOKIE_HTTPONLY=True,
    SESSION_COOKIE_SAMESITE="Lax",
    JSON_SORT_KEYS=False,
)

engine = Engine(DB_PATH)
if seed(engine):
    print("Seeded demo data.")


# ----------------------------------------------------------------------
# background job: SLA check every 5 s, notification delivery, hourly refresh
# ----------------------------------------------------------------------
def _worker():
    while True:
        try:
            engine.tick()
        except Exception as exc:  # keep the worker alive
            print("worker error:", exc)
        time.sleep(5)


if os.environ.get("CCMS_NO_WORKER") != "1":
    threading.Thread(target=_worker, daemon=True).start()


# ----------------------------------------------------------------------
# auth helpers
# ----------------------------------------------------------------------
def current_user():
    uid = session.get("uid")
    if not uid:
        return None
    row = engine.db.execute("SELECT id, username, name, role, office, reg_no, title FROM users WHERE id=?",
                            (uid,)).fetchone()
    return dict(row) if row else None


@app.before_request
def load_user():
    # one shared SQLite connection: serialise request handling on the engine lock
    if request.path.startswith("/static/"):
        return None
    engine.lock.acquire()
    g.locked = True
    g.user = current_user()
    if "csrf" not in session:
        session["csrf"] = secrets.token_hex(16)
    if request.method == "POST":
        token = request.headers.get("X-CSRF-Token") or request.form.get("csrf")
        if token != session["csrf"]:
            abort(400, "Invalid CSRF token")


@app.teardown_request
def release_lock(exc=None):
    if g.pop("locked", False):
        engine.lock.release()


def login_required(*roles):
    def deco(fn):
        @wraps(fn)
        def wrapper(*a, **kw):
            if g.user is None:
                if request.path.startswith("/api/"):
                    return jsonify(error="Please log in"), 401
                return redirect(url_for("login", next=request.path))
            if roles and g.user["role"] not in roles:
                if request.path.startswith("/api/"):
                    return jsonify(error="Not allowed for your role"), 403
                abort(403)
            return fn(*a, **kw)
        return wrapper
    return deco


@app.context_processor
def inject():
    return {"me": g.get("user"), "csrf": session.get("csrf"), "C": C}


@app.template_filter("ago")
def ago(ts):
    if not ts:
        return "-"
    d = engine.now() - ts
    if d < 60:
        return "just now"
    if d < 3600:
        return f"{int(d // 60)} min ago"
    if d < 86400:
        return f"{int(d // 3600)} h ago"
    return f"{int(d // 86400)} d ago"


@app.template_filter("initials")
def initials(name):
    w = [x for x in name.split() if not x.endswith(".")]
    return (w[0][0] + (w[-1][0] if len(w) > 1 else "")).upper() if w else "?"


@app.template_filter("dt")
def dt(ts):
    return datetime.fromtimestamp(ts).strftime("%d %b %Y, %I:%M %p") if ts else "-"


def ok(**kw):
    return jsonify(ok=True, **kw)


@app.errorhandler(EngineError)
def engine_error(e):
    return jsonify(ok=False, error=str(e)), 400


# ----------------------------------------------------------------------
# pages
# ----------------------------------------------------------------------
@app.route("/login", methods=["GET", "POST"])
def login():
    if request.method == "POST":
        u = request.form.get("username", "").strip().lower()
        p = request.form.get("password", "")
        row = engine.db.execute("SELECT * FROM users WHERE username=?", (u,)).fetchone()
        if row and check_password_hash(row["password_hash"], p):
            session.clear()
            session["uid"] = row["id"]
            session["csrf"] = secrets.token_hex(16)
            nxt = request.args.get("next")
            return redirect(nxt if nxt and nxt.startswith("/") and not nxt.startswith("//") else url_for("home"))
        flash("Incorrect username or password.")
    return render_template("login.html")


@app.route("/logout")
def logout():
    session.clear()
    return redirect(url_for("login"))


@app.route("/")
@login_required()
def home():
    return redirect(url_for({"student": "student_home", "staff": "staff_home", "monitor": "monitor_home"}[g.user["role"]]))


@app.route("/student")
@login_required("student")
def student_home():
    mine = [engine.summary(t, g.user) for t in engine.search(mine_user=g.user["id"], sort="created")]
    return render_template("student.html", mine=mine)


@app.route("/report")
@login_required("student")
def report_page():
    return render_template("report.html")


@app.route("/tickets/<tid>")
@login_required()
def ticket_page(tid):
    try:
        d = engine.detail(tid.upper(), g.user)
    except EngineError:
        abort(404)
    return render_template("ticket.html", t=d)


@app.route("/tickets")
@login_required()
def tickets_page():
    return render_template("tickets.html")


@app.route("/staff")
@login_required("staff")
def staff_home():
    return render_template("staff.html")


@app.route("/monitor")
@login_required("monitor")
def monitor_home():
    return render_template("monitor.html")


@app.route("/map")
@login_required()
def map_page():
    return render_template("map.html")


@app.route("/guide")
@login_required()
def guide_page():
    return render_template("guide.html")


@app.route("/lab")
@login_required()
def lab_page():
    return render_template("lab.html")


@app.route("/monitor/export.csv")
@login_required("monitor")
def export_csv():
    now = engine.now()
    rows = engine.search(date_from=now - 30 * 86400, sort="created", desc=False, limit=100000)
    buf = io.StringIO()
    w = csv.writer(buf)
    w.writerow(["Ticket", "Created", "Category", "Location", "Severity", "Office", "Status", "Reports",
                "Escalation level", "Resolved", "Hours to resolve", "Met SLA", "Rating"])
    for t in rows:
        hrs = round((t.resolved_at - t.created_at) / 3600, 1) if t.resolved_at else ""
        w.writerow([t.id, dt(t.created_at), C.CATEGORIES[t.category][0], t.location, C.SEVERITY[t.severity],
                    t.office, t.status, t.report_count, t.level, dt(t.resolved_at) if t.resolved_at else "", hrs,
                    ("Yes" if t.resolved_at <= t.due_at else "No") if t.resolved_at else "", t.rating or ""])
    return Response(buf.getvalue(), mimetype="text/csv",
                    headers={"Content-Disposition": f"attachment; filename=ccms_monthly_{datetime.now():%Y_%m}.csv"})


# ----------------------------------------------------------------------
# JSON API
# ----------------------------------------------------------------------
@app.route("/api/meta")
@login_required()
def api_meta():
    return jsonify(
        categories=[{"key": k, "label": v[0], "office": v[1], "icon": v[2], "hint": v[3]} for k, v in C.CATEGORIES.items()],
        buildings=[{"id": k, "name": v[0], "x": v[1], "y": v[2], "critical": v[3], "spots": v[4]} for k, v in C.BUILDINGS.items()],
        teams=[{"id": k, "name": v[0], "x": v[1], "y": v[2], "office": v[3]} for k, v in C.TEAM_BASES.items()],
        edges=[{"u": u, "v": v, "w": w} for u, v, w in engine.graph.edges()],
        offices=C.OFFICES, severity=C.SEVERITY, sla=C.SLA_HOURS, geo=C.geometry(),
    )


@app.route("/api/autocomplete")
@login_required()
def api_autocomplete():
    q = request.args.get("q", "")
    out = []
    for label in engine.trie.starts_with(q, 8):
        bid, spot = engine.location_lookup.get(label)
        out.append({"label": label, "building": bid, "spot": spot})
    return jsonify(results=out, trie_nodes=engine.trie.node_count)


@app.route("/api/dupcheck")
@login_required()
def api_dupcheck():
    d = engine.check_duplicate(request.args.get("building"), request.args.get("spot"), request.args.get("category"))
    return jsonify(duplicate=d)


@app.route("/api/route")
@login_required()
def api_route():
    b, cat = request.args.get("building"), request.args.get("category")
    office = request.args.get("office") or (C.CATEGORIES[cat][1] if cat in C.CATEGORIES else None)
    if b not in C.BUILDINGS or office not in C.OFFICES:
        return jsonify(error="bad request"), 400
    return jsonify(lab.dijkstra_trace(engine, b, office))


@app.route("/api/report", methods=["POST"])
@login_required("student")
def api_report():
    f = request.get_json(force=True)
    res = engine.submit(g.user, f.get("category"), f.get("building"), f.get("spot"), f.get("severity", 2),
                        f.get("description"), bool(f.get("anonymous")))
    engine.dispatch()
    return ok(**res)


@app.route("/api/tickets/<tid>/metoo", methods=["POST"])
@login_required("student")
def api_metoo(tid):
    res = engine.me_too(g.user, tid.upper())
    engine.dispatch()
    return ok(**res)


@app.route("/api/tickets/<tid>/status", methods=["POST"])
@login_required("staff")
def api_status(tid):
    f = request.get_json(force=True)
    engine.update_status(g.user, tid.upper(), f.get("status"), (f.get("note") or "").strip()[:300] or None)
    engine.dispatch()
    return ok()


@app.route("/api/staff/next", methods=["POST"])
@login_required("staff")
def api_next():
    tid = engine.take_next(g.user)
    return ok(id=tid)


@app.route("/api/staff/undo", methods=["POST"])
@login_required("staff")
def api_undo():
    t = engine.undo(g.user)
    return ok(id=t.id, status=t.status)


@app.route("/api/staff/queue")
@login_required("staff")
def api_queue():
    office = g.user["office"]
    with engine.lock:
        queue = [engine.summary(t, g.user) for t in engine.queue_for(office)]
        heap = engine.office_heaps.get(office).array()
        undo = engine.undo_depth(g.user["id"])
        recent = [engine.summary(t, g.user) for t in engine.search(office=office, status="Resolved", sort="created")[:6]]
    return jsonify(queue=queue, heap=[{"id": i, "p": p} for i, p in heap], undo=undo, resolved=recent,
                   activity=engine.activity(10, office))


@app.route("/api/tickets/<tid>/confirm", methods=["POST"])
@login_required("student")
def api_confirm(tid):
    f = request.get_json(force=True)
    engine.confirm(g.user, tid.upper(), f.get("rating", 5), f.get("feedback", ""))
    engine.dispatch()
    return ok()


@app.route("/api/tickets/<tid>/reopen", methods=["POST"])
@login_required("student")
def api_reopen(tid):
    f = request.get_json(force=True)
    engine.reopen(g.user, tid.upper(), f.get("reason", ""))
    engine.dispatch()
    return ok()


@app.route("/api/tickets/<tid>/escalate", methods=["POST"])
@login_required("monitor")
def api_escalate(tid):
    engine.escalate(g.user, tid.upper(), (request.get_json(force=True) or {}).get("note"))
    engine.dispatch()
    return ok()


@app.route("/api/tickets/<tid>/reassign", methods=["POST"])
@login_required("monitor")
def api_reassign(tid):
    engine.reassign(g.user, tid.upper(), request.get_json(force=True).get("office"))
    engine.dispatch()
    return ok()


@app.route("/api/tickets")
@login_required()
def api_tickets():
    a = request.args

    def day(s, end=False):
        if not s:
            return None
        ts = datetime.strptime(s, "%Y-%m-%d").timestamp()
        return ts + 86399 if end else ts
    t0 = time.perf_counter()
    rows = engine.search(q=a.get("q", ""), status=a.get("status", ""), category=a.get("category", ""),
                         office=a.get("office", ""), building=a.get("building", ""),
                         date_from=day(a.get("from")), date_to=day(a.get("to"), True),
                         sort=a.get("sort", "created"), desc=a.get("dir", "desc") == "desc",
                         mine_user=g.user["id"] if a.get("mine") else None)
    ms = (time.perf_counter() - t0) * 1000
    return jsonify(tickets=[engine.summary(t, g.user) for t in rows], ms=round(ms, 2), total=len(engine.tickets))


@app.route("/api/tickets/<tid>")
@login_required()
def api_ticket(tid):
    return jsonify(engine.detail(tid.upper(), g.user))


@app.route("/api/dashboard")
@login_required("monitor", "staff")
def api_dashboard():
    d = engine.dashboard()
    d["activity"] = engine.activity(12)
    return jsonify(d)


@app.route("/api/map")
@login_required()
def api_map():
    with engine.lock:
        per = {}
        for t in engine.tickets.values():
            if t.is_open:
                b = per.setdefault(t.building, {"open": 0, "critical": 0, "overdue": 0, "reports": 0, "tickets": []})
                b["open"] += 1
                b["reports"] += t.report_count
                b["critical"] += t.severity == 4
                b["overdue"] += engine.now() > t.due_at
                b["tickets"].append(engine.summary(t, g.user))
        for b in per.values():
            b["tickets"].sort(key=lambda x: -(x["priority"] or 0))
    return jsonify(buildings=per)


@app.route("/api/notifications")
@login_required()
def api_notifications():
    engine.dispatch()
    u = g.user
    clauses = ["(recipient_kind='user' AND recipient=?)"]
    args = [str(u["id"])]
    if u["role"] == "staff":
        clauses.append("(recipient_kind='office' AND recipient=?)")
        args.append(u["office"])
    if u["role"] == "monitor":
        clauses.append("(recipient_kind='role' AND recipient='monitor')")
    since = float(request.args.get("since", 0) or 0)
    where = " OR ".join(clauses)
    with engine.lock:
        rows = engine.db.execute(f"SELECT * FROM notifications WHERE ({where}) ORDER BY id DESC LIMIT 25", args).fetchall()
        unread = engine.db.execute(f"SELECT COUNT(*) FROM notifications WHERE ({where}) AND read=0", args).fetchone()[0]
    items = [dict(r) for r in rows]
    return jsonify(items=items, unread=unread, latest=max([r["id"] for r in items], default=0),
                   new=[r for r in items if r["id"] > since] if since else [], now=engine.now(),
                   offset_hours=round(engine.offset / 3600, 2))


@app.route("/api/notifications/read", methods=["POST"])
@login_required()
def api_notifications_read():
    u = g.user
    with engine.lock:
        engine.db.execute("UPDATE notifications SET read=1 WHERE (recipient_kind='user' AND recipient=?) "
                          "OR (recipient_kind='office' AND recipient=?) OR (recipient_kind='role' AND recipient=?)",
                          (str(u["id"]), u["office"] or "-", u["role"] if u["role"] == "monitor" else "-"))
        engine.db.commit()
    return ok()


@app.route("/api/time-warp", methods=["POST"])
@login_required("monitor")
def api_time_warp():
    hours = float(request.get_json(force=True).get("hours", 0))
    if not -24 * 30 <= hours <= 24 * 7:
        return jsonify(ok=False, error="Out of range"), 400
    return ok(**engine.time_warp(hours))


@app.route("/api/time-reset", methods=["POST"])
@login_required("monitor")
def api_time_reset():
    return ok(**engine.time_warp(-engine.offset / 3600))


# --- Campus Guide ------------------------------------------------------
WATCH = {"lights": "Poor lighting reported", "power": "Power problem reported", "water_leak": "Wet floor / leak reported",
         "safety": "Safety concern reported", "building": "Door or window damage reported", "cleanliness": "Cleaning in progress"}


@app.route("/api/guide")
@login_required()
def api_guide():
    with engine.lock:
        issues = {}
        for t in engine.tickets.values():
            if t.is_open:
                issues[t.building] = issues.get(t.building, 0) + 1
    places = []
    for bid, (name, x, y, crit, spots) in C.BUILDINGS.items():
        tag, w, h, hours, desc, amen = C.PLACES[bid]
        places.append({"id": bid, "name": name, "x": x, "y": y, "w": w, "h": h, "tag": tag, "hours": hours,
                       "desc": desc, "amenities": amen, "spots": spots, "critical": crit, "issues": issues.get(bid, 0)})
    return jsonify(places=places, tags={k: {"label": v[0], "color": v[1], "icon": v[2]} for k, v in C.TAGS.items()},
                   points=[{"id": k, "name": v[0], "x": v[1], "y": v[2], "office": v[3]} for k, v in C.TEAM_BASES.items()],
                   edges=[{"u": u, "v": v, "w": w} for u, v, w in engine.graph.edges()], geo=C.geometry(),
                   can_report=g.user["role"] == "student")


@app.route("/api/guide/route")
@login_required()
def api_guide_route():
    a, b = request.args.get("from"), request.args.get("to")
    if a not in C.BUILDINGS or b not in C.BUILDINGS:
        return jsonify(error="Choose two places"), 400
    t0 = time.perf_counter()
    dist, prev, steps = engine.graph.dijkstra(a, record=True)
    path = engine.graph.path_to(prev, b)
    ms = (time.perf_counter() - t0) * 1000
    on_route = set(path)
    alerts = []
    with engine.lock:
        for t in engine.tickets.values():
            if t.is_open and t.building in on_route and t.category in WATCH:
                alerts.append({"id": t.id, "building": t.building, "name": C.BUILDINGS[t.building][0],
                               "spot": t.spot, "msg": WATCH[t.category], "severity": t.severity})
    alerts.sort(key=lambda x: -x["severity"])
    return jsonify(path=path, names=[C.node_name(n) for n in path], distance=dist.get(b),
                   settled=sum(1 for s in steps if s["type"] == "visit"), ms=round(ms, 2), alerts=alerts[:4])


# --- DSA Lab -----------------------------------------------------------
@app.route("/api/lab/heap")
@login_required()
def api_lab_heap():
    office = request.args.get("office") or C.OFFICES[0]
    if office not in C.OFFICES:
        return jsonify(error="bad office"), 400
    return jsonify(lab.heap_view(engine, office))


@app.route("/api/lab/heap-sandbox", methods=["POST"])
@login_required()
def api_lab_heap_sandbox():
    f = request.get_json(force=True)
    return jsonify(lab.heap_sandbox(f.get("values", []), f.get("op"), f.get("value")))


@app.route("/api/lab/trie")
@login_required()
def api_lab_trie():
    return jsonify(engine.trie.explain(request.args.get("q", ""), depth=max(0, min(8, int(request.args.get("depth", 5))))))


@app.route("/api/lab/hash")
@login_required()
def api_lab_hash():
    return jsonify(lab.hash_view(engine, request.args.get("key", "")))


@app.route("/api/lab/deadlines")
@login_required()
def api_lab_deadlines():
    return jsonify(lab.deadlines(engine))


@app.route("/api/lab/linear")
@login_required()
def api_lab_linear():
    return jsonify(lab.linear_view(engine))


@app.route("/api/lab/benchmark", methods=["POST"])
@login_required()
def api_lab_benchmark():
    # pure computation on private structures: release the shared lock while it runs
    if g.pop("locked", False):
        engine.lock.release()
    return jsonify(rows=lab.benchmark())


if __name__ == "__main__":
    port = int(os.environ.get("PORT", 5000))
    print(f"\n  CCMS running at  http://127.0.0.1:{port}\n  Demo password for every account: demo123\n")
    app.run(host=os.environ.get("HOST", "127.0.0.1"), port=port, debug=False, threaded=True)
