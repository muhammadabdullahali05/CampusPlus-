"""Integration tests: report -> merge -> route -> escalate -> resolve -> confirm / reopen, plus the web API."""
import os
import sys

import pytest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from ccms.engine import Engine, EngineError  # noqa: E402
from ccms.seed import seed  # noqa: E402


@pytest.fixture
def eng(tmp_path):
    e = Engine(str(tmp_path / "t.db"))
    seed(e)
    return e


def user(e, name):
    return dict(e.db.execute("SELECT * FROM users WHERE username=?", (name,)).fetchone())


def test_seed_consistent(eng):
    assert len(eng.tickets) > 50
    for o in eng.office_heaps.keys():
        assert eng.office_heaps.get(o).is_valid()
    for t in eng.tickets.values():
        if t.is_open:
            assert eng.open_index.get(t.dup_key) == t.id


def test_full_lifecycle(eng):
    ali, fah, staff = user(eng, "ali"), user(eng, "faheem"), user(eng, "electrical")
    r = eng.submit(ali, "lights", "mosque", "Prayer Hall", 2, "Two tube lights are not working in the prayer hall.")
    assert not r["merged"] and r["office"] == "Electrical"
    tid = r["id"]
    p1 = eng.office_heaps.get("Electrical").priority_of(tid)
    m = eng.submit(fah, "lights", "mosque", "Prayer Hall", 2, "Same problem here, lights are off.")
    assert m["merged"] and m["id"] == tid and m["reports"] == 2
    assert eng.office_heaps.get("Electrical").priority_of(tid) > p1           # update-key raised it
    assert eng.me_too(fah, tid)["already"]                                     # no double counting

    eng.update_status(staff, tid, "In Progress")
    eng.update_status(staff, tid, "Resolved")
    assert not eng.office_heaps.get("Electrical").contains(tid)
    assert eng.check_duplicate("mosque", "Prayer Hall", "lights") is None
    eng.undo(staff)                                                            # stack pop: back to In Progress
    assert eng.tickets.get(tid).status == "In Progress" and eng.office_heaps.get("Electrical").contains(tid)
    eng.update_status(staff, tid, "Resolved")
    with pytest.raises(EngineError):
        eng.confirm(user(eng, "student"), tid, 5)                              # not a reporter
    eng.reopen(fah, tid, "still dark")
    assert eng.tickets.get(tid).status == "Reopened"
    eng.update_status(staff, tid, "Resolved")
    eng.confirm(ali, tid, 5, "Great")
    t = eng.tickets.get(tid)
    assert t.status == "Closed" and t.rating == 5
    kinds = [h["kind"] for h in eng.timelines.get(tid)]
    assert kinds[:3] == ["created", "routed", "merged"] and kinds[-1] == "closed"


def test_wrong_office_and_bad_transition(eng):
    ali = user(eng, "ali")
    tid = eng.submit(ali, "wifi", "mosque", "Ablution Area", 1, "Wi-Fi not reachable at all here.")["id"]
    with pytest.raises(EngineError):
        eng.update_status(user(eng, "maintenance"), tid, "Resolved")
    with pytest.raises(EngineError):
        eng.update_status(user(eng, "it"), tid, "Closed")


def test_sla_escalation_with_time_warp(eng):
    ali = user(eng, "ali")
    tid = eng.submit(ali, "power", "mosque", "Prayer Hall", 4, "No power at all, sockets sparking.")["id"]
    assert eng.tickets.get(tid).level == 1
    eng.time_warp(4.1)
    assert eng.tickets.get(tid).level == 2
    eng.time_warp(4.1)
    assert eng.tickets.get(tid).level == 3
    msgs = [r["message"] for r in eng.db.execute("SELECT message FROM notifications WHERE ticket_id=?", (tid,))]
    assert any("LEVEL 3" in m for m in msgs)
    eng.time_warp(-8.2)


def test_restart_rebuilds_structures(eng, tmp_path):
    ali = user(eng, "ali")
    tid = eng.submit(ali, "furniture", "mosque", "Prayer Hall", 2, "Broken rack for shoes near the door.")["id"]
    e2 = Engine(str(tmp_path / "t.db"))
    assert e2.tickets.get(tid) is not None
    assert e2.office_heaps.get("Maintenance").contains(tid)
    assert e2.check_duplicate("mosque", "Prayer Hall", "furniture")["id"] == tid


def test_search_and_dashboard(eng):
    res = eng.search(q="wifi")
    assert res and all("Wi-Fi" in eng.summary(t)["category_label"] or "wifi" in t.description.lower() for t in res)
    d = eng.dashboard()
    assert d["kpi"]["total"] == len(eng.tickets) and len(d["trend"]) == 14 and len(d["hotspots"]) == 5


def test_web_api(tmp_path, monkeypatch):
    monkeypatch.setenv("CCMS_DB", str(tmp_path / "web.db"))
    monkeypatch.setenv("CCMS_NO_WORKER", "1")
    import importlib
    import app as appmod
    importlib.reload(appmod)
    c = appmod.app.test_client()
    assert c.get("/student").status_code == 302                                # login required
    c.get("/login")
    with c.session_transaction() as s:
        csrf = s["csrf"]
    c.post("/login", data={"username": "ali", "password": "demo123", "csrf": csrf})
    with c.session_transaction() as s:
        csrf = s["csrf"]
    h = {"X-CSRF-Token": csrf}
    for url in ["/student", "/report", "/tickets", "/map", "/lab", "/guide"]:
        assert c.get(url).status_code == 200, url
    assert c.get("/monitor").status_code == 403                                # role check
    r = c.post("/api/report", json={"category": "waste", "building": "mosque", "spot": "Prayer Hall",
                                    "severity": 2, "description": "Overflowing bin near the entrance."}, headers=h)
    assert r.json["ok"] and r.json["id"].startswith("CC-")
    assert c.post("/api/report", json={}, headers={}).status_code == 400       # CSRF
    assert c.get("/api/autocomplete?q=lab").json["results"]
    assert c.get(f"/tickets/{r.json['id']}").status_code == 200


def test_campus_guide_routes(tmp_path, monkeypatch):
    """Every pair of places on the real NUTECH map is connected, and the route API agrees with the graph."""
    monkeypatch.setenv("CCMS_DB", str(tmp_path / "guide.db"))
    monkeypatch.setenv("CCMS_NO_WORKER", "1")
    import importlib
    import app as appmod
    from ccms import campus as C
    importlib.reload(appmod)
    eng = appmod.engine
    for src in C.BUILDINGS:
        dist, prev, _ = eng.graph.dijkstra(src)
        assert all(b in dist for b in C.BUILDINGS), src                       # graph is connected
    c = appmod.app.test_client()
    c.get("/login")
    with c.session_transaction() as s:
        csrf = s["csrf"]
    c.post("/login", data={"username": "faheem", "password": "demo123", "csrf": csrf})
    g = c.get("/api/guide").json
    assert len(g["places"]) == len(C.BUILDINGS) and g["geo"]["boundary"]
    r = c.get("/api/guide/route?from=main_gate&to=library").json
    assert r["path"][0] == "main_gate" and r["path"][-1] == "library"
    legs = sum(C.walk_distance(a, b) for a, b in zip(r["path"], r["path"][1:]))
    assert legs == r["distance"] and 150 < r["distance"] < 600                 # plausible real walk in metres
    assert c.get("/api/guide/route?from=main_gate&to=nowhere").status_code == 400
