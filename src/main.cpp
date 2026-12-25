// CampusPulse - campus complaint management for NUTECH University.
// Web server: Crow (C++), pages rendered with inja templates, data in SQLite.
//
// Run:  CampusPulse            then open http://127.0.0.1:5000
//       CampusPulse --reset    fresh demo data
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>

#define CROW_DISABLE_STATIC_DIR
#include "crow_all.h"
#include "inja.hpp"

#include "auth.hpp"
#include "campus.hpp"
#include "engine.hpp"
#include "lab.hpp"
#include "seed.hpp"

#ifdef _WIN32
#include <windows.h>   // SetConsoleOutputCP: print the DSA trace arrows and symbols correctly
#endif

namespace fs = std::filesystem;
using std::string;

static const char* APP_NAME = "CampusPulse";

// ---------------------------------------------------------------------------
// sessions: random token in an HTTP-only cookie -> server-side session
// ---------------------------------------------------------------------------
struct Session { long long uid = 0; string csrf, flash; };

class Sessions {
    std::mutex m_;
    std::map<string, Session> by_token_;
public:
    // Returns the token (new or existing) and a copy of the session.
    std::pair<string, Session> load(const crow::request& req) {
        string cookie = req.get_header_value("Cookie"), token;
        size_t p = cookie.find("cp_session=");
        if (p != string::npos) { token = cookie.substr(p + 11); token = token.substr(0, token.find(';')); }
        std::lock_guard<std::mutex> g(m_);
        auto it = by_token_.find(token);
        if (token.empty() || it == by_token_.end()) {
            token = auth::random_token(24);
            Session s; s.csrf = auth::random_token(16);
            by_token_[token] = s;
            return {token, s};
        }
        return {token, it->second};
    }
    void store(const string& token, const Session& s) { std::lock_guard<std::mutex> g(m_); by_token_[token] = s; }
    void drop(const string& token) { std::lock_guard<std::mutex> g(m_); by_token_.erase(token); }
};

// ---------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------
static string html_escape(const string& s) {
    string o;
    o.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break; case '<': o += "&lt;"; break; case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break; case '\'': o += "&#39;"; break; default: o += c;
        }
    }
    return o;
}
// Escape every string in a JSON value, so template output is safe HTML.
static json escape_all(const json& v) {
    if (v.is_string()) return html_escape(v.get<string>());
    if (v.is_array()) { json a = json::array(); for (auto& x : v) a.push_back(escape_all(x)); return a; }
    if (v.is_object()) { json o = json::object(); for (auto& [k, x] : v.items()) o[k] = escape_all(x); return o; }
    return v;
}
// JSON for embedding in a <script> block.
static string script_json(const json& v) {
    string s = v.dump(-1, ' ', false, json::error_handler_t::replace), o;
    for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '<') o += "\\u003c"; else o += s[i]; }
    return o;
}
static string fmt_time(double ts, const char* f = "%d %b %Y, %I:%M %p") {
    if (ts <= 0) return "-";
    time_t t = (time_t)ts; std::tm lt{};
#ifdef _WIN32
    localtime_s(&lt, &t);
#else
    localtime_r(&t, &lt);
#endif
    char b[64]; strftime(b, sizeof b, f, &lt);
    return b;
}
static string ago(const Engine& e, const json& ts) {
    if (!ts.is_number()) return "-";
    double d = e.now() - ts.get<double>();
    if (d < 60) return "just now";
    if (d < 3600) return std::to_string((int)(d / 60)) + " min ago";
    if (d < 86400) return std::to_string((int)(d / 3600)) + " h ago";
    return std::to_string((int)(d / 86400)) + " d ago";
}
static string initials(const string& name) {
    std::istringstream is(name); string w; std::vector<string> ws;
    while (is >> w) if (w.back() != '.') ws.push_back(w);
    if (ws.empty()) return "?";
    string r(1, (char)std::toupper((unsigned char)ws[0][0]));
    if (ws.size() > 1) r += (char)std::toupper((unsigned char)ws.back()[0]);
    return r;
}
static string upper(string s) { for (auto& c : s) c = (char)std::toupper((unsigned char)c); return s; }
static string qparam(const crow::request& req, const char* k) { const char* v = req.url_params.get(k); return v ? v : ""; }

static crow::response json_resp(const json& j, int code = 200) {
    crow::response r(code, j.dump(-1, ' ', false, json::error_handler_t::replace));
    r.set_header("Content-Type", "application/json");
    return r;
}
static crow::response ok(json extra = json::object()) { extra["ok"] = true; json o = {{"ok", true}}; o.update(extra); return json_resp(o); }
static crow::response err(const string& m, int code = 400) { return json_resp({{"ok", false}, {"error", m}}, code); }
static crow::response redirect(const string& to) { crow::response r(302); r.set_header("Location", to); return r; }

static fs::path find_root(const char* argv0) {
    if (const char* r = std::getenv("CP_ROOT")) return r;
    for (fs::path p : {fs::current_path(), fs::absolute(argv0).parent_path(), fs::absolute(argv0).parent_path().parent_path()})
        if (fs::exists(p / "templates" / "base.html")) return p;
    return fs::current_path();
}

// ---------------------------------------------------------------------------
int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    fs::path root = find_root(argv[0]);
    string db_path = std::getenv("CP_DB") ? std::getenv("CP_DB") : (root / "instance" / "campuspulse.db").string();
    fs::create_directories(fs::path(db_path).parent_path());
    bool reset = false;
    for (int i = 1; i < argc; ++i) if (string(argv[i]) == "--reset") reset = true;
    if (reset && fs::exists(db_path)) {
        fs::remove(db_path); fs::remove(db_path + "-wal"); fs::remove(db_path + "-shm");
        std::puts("Database reset.");
    }

    Engine engine(db_path);
    if (seed(engine)) std::puts("Seeded demo data.");
    ensure_accounts(engine);

    // background job: SLA check every 5 s, notification delivery, hourly refresh
    std::atomic<bool> running{true};
    std::thread worker([&] {
        if (std::getenv("CP_NO_WORKER")) return;
        while (running) {
            try { engine.tick(); } catch (const std::exception& ex) { std::fprintf(stderr, "worker error: %s\n", ex.what()); }
            for (int i = 0; i < 50 && running; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    });

    inja::Environment env((root / "templates").string() + "/");
    Sessions sessions;

    // request context: session, CSRF check, user lookup
    struct Ctx { string token; Session s; std::optional<User> user; bool csrf_ok = true; };
    auto context = [&](const crow::request& req) {
        Ctx c;
        std::tie(c.token, c.s) = sessions.load(req);
        if (c.s.uid) {
            std::lock_guard<std::recursive_mutex> g(engine.mtx);
            json r = engine.db.one("SELECT id, username, name, role, office, reg_no, title FROM users WHERE id=?", {c.s.uid});
            if (!r.is_null()) c.user = User::from_row(r);
        }
        if (req.method == crow::HTTPMethod::Post) {
            string tok = req.get_header_value("X-CSRF-Token");
            if (tok.empty()) { crow::query_string qs("?" + req.body); if (qs.get("csrf")) tok = qs.get("csrf"); }
            c.csrf_ok = !tok.empty() && tok == c.s.csrf;
        }
        return c;
    };
    auto with_cookie = [](crow::response r, const string& token) {
        r.add_header("Set-Cookie", "cp_session=" + token + "; Path=/; HttpOnly; SameSite=Lax");
        return r;
    };

    // render a page with the shared layout data
    auto render = [&](const string& tpl, const Ctx& c, const string& endpoint, json data = json::object()) {
        json me = c.user->to_json();
        me["initials"] = initials(c.user->name);
        me["subtitle"] = !c.user->title.empty() ? c.user->title : c.user->reg_no + " · Student";
        json d = escape_all(data);
        d["me"] = escape_all(me);
        d["ep"] = endpoint;
        d["csrf"] = c.s.csrf;
        d["app"] = APP_NAME;
        d["me_json"] = script_json({{"id", c.user->id}, {"role", c.user->role},
                                    {"office", c.user->office.empty() ? json() : json(c.user->office)}, {"name", c.user->name}});
        d["offices"] = escape_all(campus::OFFICES);
        // navigation for the top tabs and the dock, by role
        json nav = json::array();
        string section;
        auto link = [&](const char* href, const char* label, const char* icon, const char* ep, const char* sec = "") {
            nav.push_back({{"href", href}, {"label", label}, {"icon", icon}, {"on", endpoint == ep}, {"section", sec != section ? sec : ""}});
            section = sec;
        };
        const string& role = c.user->role;
        // two portals: students get the Student portal, every office, the faculty monitor and the Rector get the Admin portal
        bool admin = role != "student";
        if (!admin) {
            link("/student", "My tickets", "house", "student_home");
            link("/report", "Report", "plus", "report_page");
            link("/tickets", "Campus issues", "list-checks", "tickets_page");
            link("/guide", "Campus guide", "navigation", "guide_page");
            link("/map", "Live map", "map", "map_page");
            link("/dsa", "DSA Map", "binary", "dsa_page");
            link("/lab", "DSA Lab", "cpu", "lab_page");
        } else {
            if (role == "rector") {
                link("/rector", "Rector oversight", "landmark", "rector_home", "Leadership");
                link("/monitor", "Operations dashboard", "layout-dashboard", "monitor_home", "Leadership");
            } else if (role == "monitor") {
                link("/monitor", "Operations dashboard", "layout-dashboard", "monitor_home", "Leadership");
                link("/oversight", "Rector oversight", "landmark", "rector_home", "Leadership");
            } else {
                link("/staff", "Work queue", "inbox", "staff_home", "My office");
            }
            link("/tickets", "All tickets", "list-checks", "tickets_page", "Issues");
            link("/guide", "Campus guide", "navigation", "guide_page", "Campus");
            link("/map", "Live map", "map", "map_page", "Campus");
            link("/dsa", "DSA Map", "binary", "dsa_page", "Data structures");
            link("/lab", "DSA Lab", "cpu", "lab_page", "Data structures");
        }
        d["nav"] = nav;
        d["portal"] = admin ? "admin" : "student";
        d["role_label"] = role == "student" ? "Student" : role == "staff" ? c.user->office + " office" : role == "monitor" ? "Faculty monitor" : "Rector";
        json cats = json::array();
        for (auto& k : campus::CATEGORIES) cats.push_back({{"key", k.key}, {"label", k.label}});
        d["categories"] = escape_all(cats);
        for (auto& [k, v] : data.items()) if (k.size() > 5 && k.substr(k.size() - 5) == "_json") d[k] = v;   // raw JSON blobs
        json page_ops = json::array();
        if (dsa::g_trace)
            for (auto& o : *dsa::g_trace) page_ops.push_back({{"ds", o.ds}, {"op", o.op}, {"cost", o.cost}, {"note", o.note}});
        d["dsa_page_json"] = script_json(page_ops);
        crow::response r(200, env.render_file(tpl, d));
        r.set_header("Content-Type", "text/html; charset=utf-8");
        return with_cookie(std::move(r), c.token);
    };

    // Shows the DSA work of each request in the server window, so the back end can be demonstrated live.
    // Silent polling requests are skipped; set CP_DSA_LOG=0 to turn it off.
    const bool dsa_log = !(std::getenv("CP_DSA_LOG") && string(std::getenv("CP_DSA_LOG")) == "0");
    auto print_trace = [dsa_log](const crow::request& req, const std::vector<dsa::TraceOp>& ops) {
        if (!dsa_log) return;
        string u = req.url;
        if (u == "/api/notifications" || u == "/api/alarms" || u == "/api/dashboard" || u == "/api/oversight" || u == "/api/staff/queue") return;
        string m = req.method == crow::HTTPMethod::Post ? "POST" : "GET";
        std::printf("\n  [DSA] %s %s\n", m.c_str(), u.c_str());
        for (auto& o : ops) std::printf("        %-20s %-40s %-16s %s\n", o.ds.c_str(), o.op.c_str(), o.cost.c_str(), o.note.c_str());
        std::fflush(stdout);
    };

    crow::SimpleApp app;
    app.loglevel(crow::LogLevel::Warning);

    // Wraps a handler: login and role checks, CSRF on POST, EngineError -> JSON 400.
    using Handler = std::function<crow::response(const crow::request&, Ctx&)>;
    auto guard = [&](std::vector<string> roles, bool api, Handler h) {
        return [&, roles, api, h](const crow::request& req) -> crow::response {
            Ctx c = context(req);
            if (!c.csrf_ok) return with_cookie(err("Your session has expired. Refresh the page and try again."), c.token);
            if (!c.user) {
                if (api) return with_cookie(err("Sign in to continue.", 401), c.token);
                string u = req.url;
                bool adm = u.rfind("/staff", 0) == 0 || u.rfind("/monitor", 0) == 0 || u.rfind("/rector", 0) == 0 ||
                           u.rfind("/oversight", 0) == 0 || u.rfind("/admin", 0) == 0;
                bool stu = u.rfind("/student", 0) == 0 || u.rfind("/report", 0) == 0;
                return with_cookie(redirect(string(adm ? "/admin/login" : stu ? "/student/login" : "/login") + "?next=" + u), c.token);
            }
            if (!roles.empty() && std::find(roles.begin(), roles.end(), c.user->role) == roles.end()) {
                if (api) return err("You don't have permission to do this.", 403);
                return with_cookie(redirect("/"), c.token);   // a page of the other portal: go to your own home
            }
            dsa::TraceScope scope;                         // records every data-structure operation of this request
            try {
                crow::response r = h(req, c);
                if (!scope.ops.empty()) {
                    print_trace(req, scope.ops);
                    if (api && !r.body.empty() && r.body[0] == '{') {   // hand the trace to the page's DSA Inspector
                        json j = json::parse(r.body, nullptr, false);
                        if (j.is_object()) {
                            json ops = json::array();
                            for (auto& o : scope.ops) ops.push_back({{"ds", o.ds}, {"op", o.op}, {"cost", o.cost}, {"note", o.note}});
                            j["_dsa"] = ops;
                            r.body = j.dump(-1, ' ', false, json::error_handler_t::replace);
                        }
                    }
                }
                return with_cookie(std::move(r), c.token);
            }
            catch (const EngineError& e) { return err(e.what()); }
            catch (const std::exception& e) { return err(string("Something went wrong. Please try again. Details: ") + e.what(), 500); }
        };
    };
    auto page = [&](std::vector<string> roles, Handler h) { return guard(std::move(roles), false, std::move(h)); };
    auto api = [&](std::vector<string> roles, Handler h) { return guard(std::move(roles), true, std::move(h)); };
    auto body = [](const crow::request& req) { json j = json::parse(req.body, nullptr, false); return j.is_object() ? j : json::object(); };

    // ----------------------------------------------------------------- static
    CROW_ROUTE(app, "/static/<path>")([&](const crow::request&, string p) {
        crow::response r;
        if (p.find("..") != string::npos) return crow::response(404);
        r.set_static_file_info_unsafe((root / "static" / p).string());
        r.set_header("Cache-Control", "public, max-age=3600");
        return r;
    });

    // Lists the photos the user dropped into static/img/campus/, so pages only ask for files that exist.
    CROW_ROUTE(app, "/api/campus-photos")([&] {
        json out = json::array();
        std::error_code ec;
        std::vector<string> names;
        for (auto& e : fs::directory_iterator(root / "static" / "img" / "campus", ec)) {
            if (!e.is_regular_file()) continue;
            string n = e.path().filename().string(), x = e.path().extension().string();
            for (auto& ch : x) ch = (char)std::tolower((unsigned char)ch);
            if (x == ".jpg" || x == ".jpeg" || x == ".png" || x == ".webp") names.push_back(n);
        }
        names = dsa::merge_sort(names, [](const string& a, const string& b) { return a < b; });
        for (auto& n : names) out.push_back(n);
        crow::response r(out.dump());
        r.set_header("Content-Type", "application/json");
        r.set_header("Cache-Control", "no-store");
        return r;
    });

    // ----------------------------------------------------------------- auth pages
    // Sign-in. /login is the portal chooser; /student/login and /admin/login are the two portals.
    // Each portal only accepts its own accounts, so a student cannot sign in to the Admin portal.
    auto login = [&](const crow::request& req, const string& portal) {
        Ctx c = context(req);
        string next = qparam(req, "next");
        if (req.method == crow::HTTPMethod::Post && !portal.empty()) {
            crow::query_string f("?" + req.body);
            string u = f.get("username") ? f.get("username") : "", p = f.get("password") ? f.get("password") : "";
            for (auto& ch : u) ch = (char)std::tolower((unsigned char)ch);
            while (!u.empty() && u.back() == ' ') u.pop_back();
            json row;
            { std::lock_guard<std::recursive_mutex> g(engine.mtx); row = engine.db.one("SELECT * FROM users WHERE username=?", {u}); }
            if (c.csrf_ok && !row.is_null() && auth::check_password(row["password_hash"].get<string>(), p)) {
                bool is_student = row["role"].get<string>() == "student";
                if (is_student != (portal == "student")) {
                    c.s.flash = is_student ? "This is a student account. Sign in through the Student portal."
                                           : "This is a staff account. Sign in through the Admin portal.";
                } else {
                    sessions.drop(c.token);
                    string token = auth::random_token(24);
                    Session s; s.uid = row["id"].get<long long>(); s.csrf = auth::random_token(16);
                    sessions.store(token, s);
                    bool safe = !next.empty() && next[0] == '/' && (next.size() < 2 || next[1] != '/');
                    return with_cookie(redirect(safe ? next : "/"), token);
                }
            } else {
                c.s.flash = "Incorrect username or password.";
            }
        }
        json d = {{"csrf", c.s.csrf}, {"flash", html_escape(c.s.flash)}, {"app", APP_NAME}, {"portal", portal},
                  {"next", html_escape(next)}};
        c.s.flash.clear();
        sessions.store(c.token, c.s);
        crow::response r(200, env.render_file("login.html", d));
        r.set_header("Content-Type", "text/html; charset=utf-8");
        return with_cookie(std::move(r), c.token);
    };
    CROW_ROUTE(app, "/login").methods("GET"_method, "POST"_method)([&](const crow::request& req) { return login(req, ""); });
    CROW_ROUTE(app, "/student/login").methods("GET"_method, "POST"_method)([&](const crow::request& req) { return login(req, "student"); });
    CROW_ROUTE(app, "/admin/login").methods("GET"_method, "POST"_method)([&](const crow::request& req) { return login(req, "admin"); });
    CROW_ROUTE(app, "/admin")(page({"staff", "monitor", "rector"}, [&](const crow::request&, Ctx& c) {
        const string& r = c.user->role;
        return redirect(r == "staff" ? "/staff" : r == "rector" ? "/rector" : "/monitor");
    }));
    CROW_ROUTE(app, "/logout")([&](const crow::request& req) {
        Ctx c = context(req);
        sessions.drop(c.token);
        if (c.user) return redirect(c.user->role == "student" ? "/student/login" : "/admin/login");
        return redirect("/login");
    });
    CROW_ROUTE(app, "/")(page({}, [&](const crow::request&, Ctx& c) {
        const string& r = c.user->role;
        return redirect(r == "student" ? "/student" : r == "staff" ? "/staff" : r == "rector" ? "/rector" : "/monitor");
    }));

    // ----------------------------------------------------------------- pages
    CROW_ROUTE(app, "/student")(page({"student"}, [&](const crow::request&, Ctx& c) {
        SearchQuery q; q.mine_user = c.user->id; q.sort = "created";
        json mine = json::array(), wait = json::array();
        int open_n = 0, closed_n = 0;
        {
            std::lock_guard<std::recursive_mutex> g(engine.mtx);
            for (auto& t : engine.search(q)) {
                json s = engine.summary(*t, &*c.user);
                if (t->is_open()) ++open_n;
                if (t->status == "Closed") ++closed_n;
                if (t->status == "Resolved") { json w = s; w["resolved_ago"] = ago(engine, s["resolved_at"]); wait.push_back(w); }
                mine.push_back(s);
            }
        }
        std::istringstream is(c.user->name); string first, second; is >> first >> second;
        return render("student.html", c, "student_home",
                      {{"first", first == "Muhammad" && !second.empty() ? second : first}, {"mine_count", mine.size()},
                       {"open_n", open_n}, {"closed_n", closed_n}, {"wait", wait}, {"mine_json", script_json(mine)}});
    }));
    CROW_ROUTE(app, "/report")(page({"student"}, [&](const crow::request&, Ctx& c) { return render("report.html", c, "report_page"); }));
    CROW_ROUTE(app, "/tickets")(page({}, [&](const crow::request&, Ctx& c) { return render("tickets.html", c, "tickets_page"); }));
    CROW_ROUTE(app, "/staff")(page({"staff"}, [&](const crow::request&, Ctx& c) { return render("staff.html", c, "staff_home"); }));
    CROW_ROUTE(app, "/monitor")(page({"monitor", "rector"}, [&](const crow::request&, Ctx& c) { return render("monitor.html", c, "monitor_home"); }));
    CROW_ROUTE(app, "/rector")(page({"rector"}, [&](const crow::request&, Ctx& c) { return render("rector.html", c, "rector_home"); }));
    CROW_ROUTE(app, "/oversight")(page({"monitor"}, [&](const crow::request&, Ctx& c) { return render("rector.html", c, "rector_home"); }));
    CROW_ROUTE(app, "/map")(page({}, [&](const crow::request&, Ctx& c) {
        return render("map.html", c, "map_page", {{"n_buildings", campus::buildings().size()}, {"n_teams", campus::teams().size()}});
    }));
    CROW_ROUTE(app, "/guide")(page({}, [&](const crow::request&, Ctx& c) { return render("guide.html", c, "guide_page"); }));
    CROW_ROUTE(app, "/dsa")(page({}, [&](const crow::request&, Ctx& c) { return render("dsa.html", c, "dsa_page"); }));
    CROW_ROUTE(app, "/lab")(page({}, [&](const crow::request&, Ctx& c) { return render("lab.html", c, "lab_page"); }));

    CROW_ROUTE(app, "/tickets/<string>")([&](const crow::request& req, string tid) {
        return page({}, [&](const crow::request&, Ctx& c) {
            json t;
            try { t = engine.detail(upper(tid), *c.user); } catch (const EngineError&) { return crow::response(404, "Ticket not found"); }
            static const std::vector<string> order = {"Open", "Assigned", "In Progress", "Resolved", "Closed"};
            string st = t["status"].get<string>();
            int cur = 0;
            for (size_t i = 0; i < order.size(); ++i) if (order[i] == st) cur = (int)i;
            json steps = json::array();
            for (size_t i = 0; i < order.size(); ++i) {
                bool done = (int)i < cur || ((int)i == cur && st == "Closed");
                bool is_cur = (int)i == cur && st != "Closed";
                steps.push_back({{"label", order[i]}, {"done", done}, {"cur", is_cur}, {"check", (int)i < cur || st == "Closed"}});
            }
            json tl = json::array();
            size_t n = t["timeline"].size(), i = 0;
            for (auto& e : t["timeline"]) {
                json x = e;
                x["when"] = fmt_time(e["created_at"].get<double>());
                x["idx"] = i; x["last"] = (++i == n);
                tl.push_back(x);
            }
            json v = t;
            v["timeline"] = tl;
            v["created_ago"] = ago(engine, t["created_at"]);
            v["due_dt"] = fmt_time(t["due_at"].get<double>());
            v["status_class"] = [&] { string s = st; s.erase(std::remove(s.begin(), s.end(), ' '), s.end()); return s; }();
            string rn, rp;
            for (auto& x : t["route_names"]) rn += (rn.empty() ? "" : " → ") + x.get<string>();
            for (auto& x : t["reporters"]) rp += (rp.empty() ? "" : ", ") + x.get<string>();
            v["route_text"] = rn; v["reporters_text"] = rp;
            v["status_lower"] = [&] { string s = st; for (auto& ch : s) ch = (char)std::tolower((unsigned char)ch); return s; }();
            bool open = t["is_open"].get<bool>();
            v["staff_can_act"] = c.user->role == "staff" && t["office"] == c.user->office && open;
            v["next_level"] = std::min(3, t["level"].get<int>() + 1);
            for (auto& el : v.items())          // inja treats "" as true, so blank text becomes null
                if (el.value().is_string() && el.value().get<string>().empty()) el.value() = nullptr;
            return render("ticket.html", c, "ticket_page", {{"t", v}, {"steps", steps}, {"t_json", script_json(t)}});
        })(req);
    });

    CROW_ROUTE(app, "/monitor/export.csv")(page({"monitor", "rector"}, [&](const crow::request&, Ctx&) {
        auto csv = [](const string& s) {
            if (s.find_first_of(",\"\n") == string::npos) return s;
            string o = "\""; for (char ch : s) { if (ch == '"') o += '"'; o += ch; } return o + "\"";
        };
        std::ostringstream out;
        out << "Ticket,Created,Category,Location,Severity,Office,Status,Reports,Escalation level,Resolved,Hours to resolve,Met SLA,Rating\r\n";
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        SearchQuery q; q.date_from = engine.now() - 30 * 86400.0; q.sort = "created"; q.desc = false; q.limit = 100000;
        for (auto& t : engine.search(q)) {
            string hrs, met, res;
            if (t->resolved_at) {
                char b[32]; snprintf(b, sizeof b, "%.1f", (*t->resolved_at - t->created_at) / 3600); hrs = b;
                met = *t->resolved_at <= t->due_at ? "Yes" : "No"; res = fmt_time(*t->resolved_at);
            }
            out << t->id << ',' << csv(fmt_time(t->created_at)) << ',' << csv(campus::category(t->category)->label) << ','
                << csv(t->location()) << ',' << campus::severity_label(t->severity) << ',' << csv(t->office) << ',' << t->status << ','
                << t->report_count << ',' << t->level << ',' << csv(res) << ',' << hrs << ',' << met << ','
                << (t->rating ? std::to_string(*t->rating) : "") << "\r\n";
        }
        crow::response r(200, out.str());
        r.set_header("Content-Type", "text/csv");
        r.set_header("Content-Disposition", "attachment; filename=campuspulse_monthly_" + fmt_time(engine.now(), "%Y_%m") + ".csv");
        return r;
    }));

    // ----------------------------------------------------------------- JSON API
    CROW_ROUTE(app, "/api/meta")(api({}, [&](const crow::request&, Ctx&) {
        json cats = json::array(), blds = json::array(), teams = json::array(), edges = json::array();
        for (auto& c : campus::CATEGORIES) cats.push_back({{"key", c.key}, {"label", c.label}, {"office", c.office}, {"icon", c.icon}, {"hint", c.hint}});
        for (auto& b : campus::buildings()) blds.push_back({{"id", b.id}, {"name", b.name}, {"x", b.x}, {"y", b.y}, {"critical", b.critical}, {"spots", b.spots}});
        for (auto& t : campus::teams()) teams.push_back({{"id", t.id}, {"name", t.name}, {"x", t.x}, {"y", t.y}, {"office", t.office}});
        for (auto& e : engine.graph.edges()) edges.push_back({{"u", e.u}, {"v", e.v}, {"w", e.w}});
        json sev = json::object(), sla = json::object();
        for (int s = 1; s <= 4; ++s) { sev[std::to_string(s)] = campus::severity_label(s); sla[std::to_string(s)] = campus::sla_hours(s); }
        return json_resp({{"categories", cats}, {"buildings", blds}, {"teams", teams}, {"edges", edges}, {"offices", campus::OFFICES},
                          {"severity", sev}, {"sla", sla}, {"geo", campus::geometry()}});
    }));
    CROW_ROUTE(app, "/api/autocomplete")(api({}, [&](const crow::request& req, Ctx&) {
        json out = json::array();
        dsa::trace("Trie", "starts_with(\"" + qparam(req, "q") + "\")", "O(L + k)",
                   "Walk L letters down the trie, then collect up to 8 places (" + std::to_string(engine.trie.node_count) + " nodes)");
        for (auto& label : engine.trie.starts_with(qparam(req, "q"), 8)) {
            auto loc = engine.location_lookup.get(label);
            out.push_back({{"label", label}, {"building", loc.first}, {"spot", loc.second}});
        }
        return json_resp({{"results", out}, {"trie_nodes", engine.trie.node_count}});
    }));
    CROW_ROUTE(app, "/api/dupcheck")(api({}, [&](const crow::request& req, Ctx&) {
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        return json_resp({{"duplicate", engine.check_duplicate(qparam(req, "building"), qparam(req, "spot"), qparam(req, "category"))}});
    }));
    CROW_ROUTE(app, "/api/route")(api({}, [&](const crow::request& req, Ctx&) {
        string b = qparam(req, "building"), cat = qparam(req, "category"), office = qparam(req, "office");
        if (office.empty() && campus::category(cat)) office = campus::category(cat)->office;
        if (!campus::building(b) || !campus::is_office(office)) return err("Choose a building and an office.");
        return json_resp(lab::dijkstra_trace(engine, b, office));
    }));
    CROW_ROUTE(app, "/api/report").methods("POST"_method)(api({"student"}, [&](const crow::request& req, Ctx& c) {
        json f = body(req);
        json res = engine.submit(*c.user, f.value("category", ""), f.value("building", ""), f.value("spot", ""),
                                 f.value("severity", 2), f.value("description", ""), f.value("anonymous", false));
        engine.dispatch();
        return ok(res);
    }));
    CROW_ROUTE(app, "/api/tickets/<string>/<string>").methods("POST"_method)([&](const crow::request& req, string tid, string action) {
        tid = upper(tid);
        static const std::map<string, std::vector<string>> roles = {
            {"metoo", {"student"}}, {"confirm", {"student"}}, {"reopen", {"student"}},
            {"status", {"staff"}}, {"escalate", {"monitor", "rector"}}, {"reassign", {"monitor"}}};
        auto it = roles.find(action);
        if (it == roles.end()) return crow::response(404);
        return api(it->second, [&](const crow::request& rq, Ctx& c) {
            json f = body(rq);
            json res = json::object();
            if (action == "metoo") res = engine.me_too(*c.user, tid);
            else if (action == "status") {
                string note = f.value("note", "");
                engine.update_status(*c.user, tid, f.value("status", ""), note.substr(0, 300));
            }
            else if (action == "confirm") engine.confirm(*c.user, tid, f.value("rating", 5), f.value("feedback", ""));
            else if (action == "reopen") engine.reopen(*c.user, tid, f.value("reason", ""));
            else if (action == "escalate") engine.escalate(*c.user, tid, f.contains("note") && f["note"].is_string() ? f["note"].get<string>() : "");
            else if (action == "reassign") engine.reassign(*c.user, tid, f.value("office", ""));
            engine.dispatch();
            return ok(res);
        })(req);
    });
    CROW_ROUTE(app, "/api/staff/next").methods("POST"_method)(api({"staff"}, [&](const crow::request&, Ctx& c) {
        return ok({{"id", engine.take_next(*c.user)}});
    }));
    CROW_ROUTE(app, "/api/staff/undo").methods("POST"_method)(api({"staff"}, [&](const crow::request&, Ctx& c) {
        TicketPtr t = engine.undo(*c.user);
        return ok({{"id", t->id}, {"status", t->status}});
    }));
    CROW_ROUTE(app, "/api/staff/queue")(api({"staff"}, [&](const crow::request&, Ctx& c) {
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        const string& office = c.user->office;
        json queue = json::array(), heap = json::array(), recent = json::array();
        for (auto& t : engine.queue_for(office)) queue.push_back(engine.summary(*t, &*c.user));
        dsa::trace("MaxHeap", office + " queue, most urgent first", "O(n log n)", std::to_string(queue.size()) + " open tickets; the array is shown as a tree");
        dsa::trace("Stack", "undo history", "O(1) top", "Your latest change is undone first");
        for (auto& [id, p] : engine.office_heaps.find(office)->array()) heap.push_back({{"id", id}, {"p", p}});
        SearchQuery q; q.office = office; q.status = "Resolved"; q.sort = "created";
        auto res = engine.search(q);
        for (size_t i = 0; i < res.size() && i < 6; ++i) recent.push_back(engine.summary(*res[i], &*c.user));
        auto L = engine.office_load(office, engine.now());
        json last = engine.db.one("SELECT message, created_at FROM notifications WHERE recipient_kind='office' AND recipient=? AND message LIKE 'Reminder%' "
                                  "ORDER BY id DESC LIMIT 1", {office});
        json load = {{"open", L.open}, {"overdue", L.overdue}, {"due_soon", L.due_soon}, {"at_rector", L.at_rector}, {"top_level", L.top_level},
                     {"longest_overdue_h", L.oldest_overdue}, {"last_reminder", last}};
        return json_resp({{"queue", queue}, {"heap", heap}, {"undo", engine.undo_depth(c.user->id)}, {"resolved", recent},
                          {"activity", engine.activity(10, office)}, {"load", load}});
    }));
    CROW_ROUTE(app, "/api/tickets")(api({}, [&](const crow::request& req, Ctx& c) {
        auto day = [](const string& s, bool end) -> std::optional<double> {
            if (s.size() != 10) return std::nullopt;
            std::tm tm{}; tm.tm_year = std::stoi(s.substr(0, 4)) - 1900; tm.tm_mon = std::stoi(s.substr(5, 2)) - 1;
            tm.tm_mday = std::stoi(s.substr(8, 2)); tm.tm_isdst = -1;
            return (double)std::mktime(&tm) + (end ? 86399 : 0);
        };
        SearchQuery q;
        q.q = qparam(req, "q"); q.status = qparam(req, "status"); q.category = qparam(req, "category");
        q.office = qparam(req, "office"); q.building = qparam(req, "building");
        q.date_from = day(qparam(req, "from"), false); q.date_to = day(qparam(req, "to"), true);
        q.sort = qparam(req, "sort").empty() ? "created" : qparam(req, "sort");
        q.desc = qparam(req, "dir") != "asc";
        if (!qparam(req, "mine").empty()) q.mine_user = c.user->id;
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        auto t0 = std::chrono::steady_clock::now();
        auto rows = engine.search(q);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        json out = json::array();
        for (auto& t : rows) out.push_back(engine.summary(*t, &*c.user));
        return json_resp({{"tickets", out}, {"ms", round_to(ms, 2)}, {"total", engine.tickets.size()}});
    }));
    CROW_ROUTE(app, "/api/tickets/<string>")([&](const crow::request& req, string tid) {
        return api({}, [&](const crow::request&, Ctx& c) { return json_resp(engine.detail(upper(tid), *c.user)); })(req);
    });
    CROW_ROUTE(app, "/api/dashboard")(api({"monitor", "staff", "rector"}, [&](const crow::request&, Ctx&) {
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        json d = engine.dashboard();
        d["activity"] = engine.activity(12);
        return json_resp(d);
    }));
    CROW_ROUTE(app, "/api/map")(api({}, [&](const crow::request&, Ctx& c) {
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        json per = json::object();
        double n = engine.now();
        for (auto& b : campus::buildings()) {
            json tl = json::array(); int open = 0, crit = 0, over = 0, reports = 0;
            std::vector<TicketPtr> ts;
            engine.tickets.for_each([&](const string&, const TicketPtr& t) { if (t->is_open() && t->building == b.id) ts.push_back(t); });
            if (ts.empty()) continue;
            for (auto& t : ts) { t->priority = engine.compute_priority(*t, n); }
            ts = dsa::merge_sort(ts, [](const TicketPtr& a, const TicketPtr& x) { return a->priority > x->priority; });
            for (auto& t : ts) {
                ++open; reports += t->report_count; crit += t->severity == 4; over += n > t->due_at;
                tl.push_back(engine.summary(*t, &*c.user));
            }
            per[b.id] = {{"open", open}, {"critical", crit}, {"overdue", over}, {"reports", reports}, {"tickets", tl}};
        }
        return json_resp({{"buildings", per}});
    }));
    CROW_ROUTE(app, "/api/notifications")(api({}, [&](const crow::request& req, Ctx& c) {
        engine.dispatch();
        const User& u = *c.user;
        string where = "(recipient_kind='user' AND recipient=?)";
        json args = {std::to_string(u.id)};
        if (u.role == "staff") { where += " OR (recipient_kind='office' AND recipient=?)"; args.push_back(u.office); }
        if (u.role == "monitor") where += " OR (recipient_kind='role' AND recipient='monitor')";
        if (u.role == "rector") where += " OR (recipient_kind='role' AND recipient='rector')";
        double since = 0;
        try { since = std::stod(qparam(req, "since").empty() ? "0" : qparam(req, "since")); } catch (...) {}
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        json items = engine.db.query("SELECT * FROM notifications WHERE (" + where + ") ORDER BY id DESC LIMIT 25", args);
        long long unread = engine.db.one("SELECT COUNT(*) AS n FROM notifications WHERE (" + where + ") AND read=0", args)["n"].get<long long>();
        long long latest = 0;
        json fresh = json::array();
        for (auto& r : items) {
            latest = std::max(latest, r["id"].get<long long>());
            if (since && r["id"].get<long long>() > since) fresh.push_back(r);
        }
        int open_now = 0;
        engine.tickets.for_each([&](const string&, const TicketPtr& t) { open_now += t->is_open(); });
        return json_resp({{"items", items}, {"unread", unread}, {"latest", latest}, {"new", fresh}, {"now", engine.now()},
                          {"offset_hours", round_to(engine.offset / 3600, 2)}, {"open_now", open_now}});
    }));
    CROW_ROUTE(app, "/api/notifications/read").methods("POST"_method)(api({}, [&](const crow::request&, Ctx& c) {
        const User& u = *c.user;
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        engine.db.exec("UPDATE notifications SET read=1 WHERE (recipient_kind='user' AND recipient=?) "
                       "OR (recipient_kind='office' AND recipient=?) OR (recipient_kind='role' AND recipient=?)",
                       {std::to_string(u.id), u.office.empty() ? "-" : u.office, u.role == "monitor" ? "monitor" : "-"});
        return ok();
    }));
    CROW_ROUTE(app, "/api/oversight")(api({"monitor", "rector"}, [&](const crow::request&, Ctx&) {
        engine.dispatch();
        return json_resp(engine.oversight());
    }));
    CROW_ROUTE(app, "/api/remind").methods("POST"_method)(api({"monitor", "rector"}, [&](const crow::request& req, Ctx& c) {
        json f = body(req);
        return ok(engine.remind(*c.user, f.value("office", ""), f.value("note", "")));
    }));
    // Live size of every data structure in the running server, for the DSA Map page.
    CROW_ROUTE(app, "/api/dsa/stats")(api({}, [&](const crow::request&, Ctx&) {
        std::lock_guard<std::recursive_mutex> g(engine.mtx);
        json heaps = json::object();
        size_t in_heaps = 0;
        for (auto& o : campus::OFFICES) { size_t n = engine.office_heaps.find(o)->size(); heaps[o] = n; in_heaps += n; }
        size_t undo = 0, timeline = 0, kw_links = 0;
        engine.undo_stacks.for_each([&](const long long&, const dsa::Stack<json>& st) { undo += st.size(); });
        engine.timelines.for_each([&](const string&, const dsa::DoublyLinkedList<json>& l) { timeline += l.size(); });
        engine.keywords.for_each([&](const string&, const dsa::HashMap<string, bool>& m) { kw_links += m.size(); });
        return json_resp({{"tickets", engine.tickets.size()}, {"open_index", engine.open_index.size()},
                          {"keywords", engine.keywords.size()}, {"keyword_links", kw_links},
                          {"office_heaps", heaps}, {"in_heaps", in_heaps}, {"deadline_heap", engine.deadline_heap.size()},
                          {"graph_nodes", engine.graph.nodes().size()}, {"trie_nodes", engine.trie.node_count},
                          {"trie_words", engine.trie.word_count}, {"queue", engine.notifications.size()},
                          {"undo", undo}, {"timeline", timeline}, {"sorted_list", engine.by_created.size()}});
    }));
    CROW_ROUTE(app, "/api/alarms")(api({"staff", "monitor", "rector"}, [&](const crow::request&, Ctx& c) {
        return json_resp({{"alarms", engine.alarms(c.user->role == "staff" ? c.user->office : "")},
                          {"hours", Engine::ALARM_HOURS}, {"now", engine.now()}});
    }));
    CROW_ROUTE(app, "/api/alarms/ack").methods("POST"_method)(api({"staff"}, [&](const crow::request&, Ctx& c) {
        int n = engine.ack_alarms(*c.user);
        engine.dispatch();
        return ok({{"acknowledged", n}});
    }));
    CROW_ROUTE(app, "/api/time-warp").methods("POST"_method)(api({"monitor"}, [&](const crow::request& req, Ctx&) {
        json f = body(req);
        double hours = f.contains("hours") && f["hours"].is_number() ? f["hours"].get<double>() : 0;
        if (hours < -24 * 30 || hours > 24 * 7) return err("Choose a smaller time change.");
        return ok(engine.time_warp(hours));
    }));
    CROW_ROUTE(app, "/api/time-reset").methods("POST"_method)(api({"monitor"}, [&](const crow::request&, Ctx&) {
        return ok(engine.time_warp(-engine.offset / 3600));
    }));

    // --- Campus Guide ----------------------------------------------------
    static const std::map<string, string> WATCH = {
        {"lights", "Poor lighting reported"}, {"power", "Power problem reported"}, {"water_leak", "Wet floor or leak reported"},
        {"safety", "Safety concern reported"}, {"building", "Door or window damage reported"}, {"cleanliness", "Cleaning needed"}};
    CROW_ROUTE(app, "/api/guide")(api({}, [&](const crow::request&, Ctx& c) {
        dsa::HashMap<string, int> issues;
        {
            std::lock_guard<std::recursive_mutex> g(engine.mtx);
            engine.tickets.for_each([&](const string&, const TicketPtr& t) { if (t->is_open()) issues.put(t->building, issues.get(t->building, 0) + 1); });
        }
        json places = json::array(), tags = json::object(), points = json::array(), edges = json::array();
        for (auto& b : campus::buildings()) {
            const campus::Place* p = campus::place(b.id);
            places.push_back({{"id", b.id}, {"name", b.name}, {"x", b.x}, {"y", b.y}, {"tag", p->tag}, {"hours", p->hours},
                              {"desc", p->desc}, {"amenities", p->amenities}, {"spots", b.spots}, {"critical", b.critical},
                              {"issues", issues.get(b.id, 0)}});
        }
        for (auto& t : campus::TAGS) tags[t.key] = {{"label", t.label}, {"color", t.color}, {"icon", t.icon}};
        for (auto& t : campus::teams()) points.push_back({{"id", t.id}, {"name", t.name}, {"x", t.x}, {"y", t.y}, {"office", t.office}});
        for (auto& e : engine.graph.edges()) edges.push_back({{"u", e.u}, {"v", e.v}, {"w", e.w}});
        return json_resp({{"places", places}, {"tags", tags}, {"points", points}, {"edges", edges}, {"geo", campus::geometry()},
                          {"can_report", c.user->role == "student"}});
    }));
    CROW_ROUTE(app, "/api/guide/route")(api({}, [&](const crow::request& req, Ctx&) {
        string a = qparam(req, "from"), b = qparam(req, "to");
        if (!campus::building(a) || !campus::building(b)) return err("Choose a start and a destination.");
        auto t0 = std::chrono::steady_clock::now();
        auto r = engine.graph.dijkstra(a, true);
        auto path = dsa::Graph::path_to(r.prev, b);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        dsa::trace("Dijkstra", "dijkstra(" + a + ") → " + b, "O((V+E) log V)",
                   "Shortest walk with our MinHeap, " + std::to_string(engine.graph.nodes().size()) + " places, " + std::to_string(round_to(ms, 2)).substr(0, 4) + " ms");
        dsa::trace("Stack", "path_to(prev)", "O(p)", "Follow prev[] back from the target, then reverse: " + std::to_string(path.size()) + " stops");
        dsa::HashMap<string, bool> on_route;
        for (auto& n : path) on_route.put(n, true);
        std::vector<json> alerts;
        {
            std::lock_guard<std::recursive_mutex> g(engine.mtx);
            engine.tickets.for_each([&](const string&, const TicketPtr& t) {
                auto w = WATCH.find(t->category);
                if (t->is_open() && on_route.contains(t->building) && w != WATCH.end())
                    alerts.push_back({{"id", t->id}, {"building", t->building}, {"name", campus::building(t->building)->name},
                                      {"spot", t->spot}, {"msg", w->second}, {"severity", t->severity}});
            });
        }
        alerts = dsa::merge_sort(alerts, [](const json& x, const json& y) { return x["severity"].get<int>() > y["severity"].get<int>(); });
        if (alerts.size() > 4) alerts.resize(4);
        json names = json::array();
        for (auto& n : path) names.push_back(campus::node_name(n));
        int settled = 0;
        for (auto& s : r.steps) settled += s.type == "visit";
        return json_resp({{"path", path}, {"names", names}, {"distance", r.dist.get(b)}, {"settled", settled},
                          {"ms", round_to(ms, 2)}, {"alerts", alerts}});
    }));

    // --- DSA Lab ---------------------------------------------------------
    CROW_ROUTE(app, "/api/lab/heap")(api({}, [&](const crow::request& req, Ctx&) {
        string office = qparam(req, "office");
        if (office.empty()) office = campus::OFFICES[0];
        if (!campus::is_office(office)) return err("Choose a valid office.");
        return json_resp(lab::heap_view(engine, office));
    }));
    CROW_ROUTE(app, "/api/lab/heap-sandbox").methods("POST"_method)(api({}, [&](const crow::request& req, Ctx&) {
        json f = body(req);
        json values = f.contains("values") && f["values"].is_array() ? f["values"] : json::array();
        double value = f.contains("value") && f["value"].is_number() ? f["value"].get<double>() : 0;
        return json_resp(lab::heap_sandbox(values, f.value("op", ""), value));
    }));
    CROW_ROUTE(app, "/api/lab/trie")(api({}, [&](const crow::request& req, Ctx&) {
        int depth = 5;
        try { if (!qparam(req, "depth").empty()) depth = std::stoi(qparam(req, "depth")); } catch (...) {}
        return json_resp(lab::trie_view(engine, qparam(req, "q"), std::max(0, std::min(8, depth))));
    }));
    CROW_ROUTE(app, "/api/lab/hash")(api({}, [&](const crow::request& req, Ctx&) { return json_resp(lab::hash_view(engine, qparam(req, "key"))); }));
    CROW_ROUTE(app, "/api/lab/deadlines")(api({}, [&](const crow::request&, Ctx&) { return json_resp(lab::deadlines(engine)); }));
    CROW_ROUTE(app, "/api/lab/linear")(api({}, [&](const crow::request&, Ctx&) { return json_resp(lab::linear_view(engine)); }));
    CROW_ROUTE(app, "/api/lab/benchmark").methods("POST"_method)(api({}, [&](const crow::request&, Ctx&) {
        return json_resp({{"rows", lab::benchmark()}});
    }));

    int port = std::getenv("PORT") ? std::atoi(std::getenv("PORT")) : 5000;
    string host = std::getenv("HOST") ? std::getenv("HOST") : "127.0.0.1";
    std::printf("\n  %s running at  http://127.0.0.1:%d\n  Demo password for every account: %s\n\n", APP_NAME, port, DEMO_PASSWORD);
    std::fflush(stdout);
    app.bindaddr(host).port(port).multithreaded().run();
    running = false;
    worker.join();
    return 0;
}
