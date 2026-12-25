#include "engine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <limits>

using std::string;

namespace {

const char* SCHEMA = R"SQL(
CREATE TABLE IF NOT EXISTS users(
  id INTEGER PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL,
  name TEXT NOT NULL, role TEXT NOT NULL CHECK(role IN ('student','staff','monitor','rector')),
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
)SQL";

const char* COLUMNS[] = {"id", "num", "category", "building", "spot", "severity", "description", "status", "office",
                         "team", "team_distance", "route", "level", "created_at", "due_at", "deadline", "updated_at",
                         "resolved_at", "closed_at", "reporter_id", "anonymous", "report_count", "assigned_to",
                         "rating", "feedback"};

bool allowed_transition(const string& from, const string& to) {
    if (from == "Open" || from == "Reopened") return to == "Assigned" || to == "In Progress" || to == "Resolved";
    if (from == "Assigned") return to == "In Progress" || to == "Resolved";
    if (from == "In Progress") return to == "Resolved";
    return false;
}

const dsa::HashMap<string, bool>& stopwords() {
    static dsa::HashMap<string, bool> s = [] {
        dsa::HashMap<string, bool> m;
        for (const char* w : {"the", "and", "for", "with", "not", "are", "was", "has", "have", "from", "this", "that", "its",
                              "into", "our", "all", "but", "near", "very", "there", "since", "been", "being", "also", "any"})
            m.put(w, true);
        return m;
    }();
    return s;
}

string to_lower(string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == string::npos ? "" : s.substr(a, b - a + 1);
}
string fmt1(double x) {                         // 12.0 -> "12", 12.5 -> "12.5"
    char b[32]; snprintf(b, sizeof b, "%.1f", round_to(x, 1));
    string s = b;
    if (s.size() > 2 && s.substr(s.size() - 2) == ".0") s.resize(s.size() - 2);
    return s;
}
json opt(const std::optional<double>& v) { return v ? json(*v) : json(); }
json opt(const std::optional<long long>& v) { return v ? json(*v) : json(); }
json opt(const std::optional<int>& v) { return v ? json(*v) : json(); }

}  // namespace

double round_to(double x, int digits) { double p = std::pow(10.0, digits); return std::round(x * p) / p; }

// ---------------------------------------------------------------------------
User User::from_row(const json& r) {
    User u;
    u.id = r.value("id", 0LL);
    auto s = [&](const char* k) { return r.contains(k) && r[k].is_string() ? r[k].get<string>() : string(); };
    u.username = s("username"); u.name = s("name"); u.role = s("role");
    u.office = s("office"); u.reg_no = s("reg_no"); u.title = s("title");
    return u;
}
json User::to_json() const {
    return {{"id", id}, {"username", username}, {"name", name}, {"role", role},
            {"office", office.empty() ? json() : json(office)}, {"reg_no", reg_no}, {"title", title}};
}

TicketPtr Ticket::from_row(const json& r) {
    auto t = std::make_shared<Ticket>();
    auto s = [&](const char* k) { return r[k].is_string() ? r[k].get<string>() : string(); };
    auto d = [&](const char* k) { return r[k].is_number() ? r[k].get<double>() : 0.0; };
    t->id = s("id"); t->num = r["num"].get<int>(); t->category = s("category"); t->building = s("building");
    t->spot = s("spot"); t->severity = r["severity"].get<int>(); t->description = s("description");
    t->status = s("status"); t->office = s("office"); t->team = s("team");
    t->team_distance = r["team_distance"].is_number() ? r["team_distance"].get<int>() : 0;
    t->route = r["route"].is_string() ? r["route"].get<string>() : "[]";
    t->level = r["level"].get<int>();
    t->created_at = d("created_at"); t->due_at = d("due_at"); t->deadline = d("deadline"); t->updated_at = d("updated_at");
    if (r["resolved_at"].is_number()) t->resolved_at = r["resolved_at"].get<double>();
    if (r["closed_at"].is_number()) t->closed_at = r["closed_at"].get<double>();
    t->reporter_id = r["reporter_id"].is_number() ? r["reporter_id"].get<long long>() : 0;
    t->anonymous = r["anonymous"].is_number() && r["anonymous"].get<int>() != 0;
    t->report_count = r["report_count"].is_number() ? r["report_count"].get<int>() : 1;
    if (r["assigned_to"].is_number()) t->assigned_to = r["assigned_to"].get<long long>();
    if (r["rating"].is_number()) t->rating = r["rating"].get<int>();
    t->feedback = s("feedback");
    return t;
}

json Ticket::to_row() const {
    return json::array({id, num, category, building, spot, severity, description, status, office,
                        team.empty() ? json() : json(team), team_distance, route, level, created_at, due_at, deadline,
                        updated_at, opt(resolved_at), opt(closed_at), reporter_id, anonymous ? 1 : 0, report_count,
                        opt(assigned_to), opt(rating), feedback.empty() ? json() : json(feedback)});
}

// ---------------------------------------------------------------------------
namespace {
string N(size_t n) { return std::to_string(n); }
}  // namespace

Engine::Engine(const string& db_path) : db(db_path) {
    db.exec_script(SCHEMA);
    // databases created before the Rector role existed: rebuild the users table with the wider role check
    json u = db.one("SELECT sql FROM sqlite_master WHERE type='table' AND name='users'");
    if (!u.is_null() && u["sql"].get<string>().find("rector") == string::npos) {
        db.exec_script(
            "PRAGMA foreign_keys = OFF; BEGIN;"
            "CREATE TABLE users_v2(id INTEGER PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL,"
            " name TEXT NOT NULL, role TEXT NOT NULL CHECK(role IN ('student','staff','monitor','rector')),"
            " office TEXT, reg_no TEXT, title TEXT);"
            "INSERT INTO users_v2(id,username,password_hash,name,role,office,reg_no,title)"
            " SELECT id,username,password_hash,name,role,office,reg_no,title FROM users;"
            "DROP TABLE users; ALTER TABLE users_v2 RENAME TO users; COMMIT; PRAGMA foreign_keys = ON;");
    }
    build_static();
    load();
}

double Engine::now() const {
    using namespace std::chrono;
    return duration<double>(system_clock::now().time_since_epoch()).count() + offset;
}

string Engine::setting(const string& key, const string& dflt) {
    json r = db.one("SELECT value FROM settings WHERE key=?", {key});
    return r.is_null() ? dflt : r["value"].get<string>();
}
void Engine::set_setting(const string& key, const string& value) {
    db.exec("INSERT INTO settings(key,value) VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value", {key, value});
}

json Engine::time_warp(double hours) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    offset += hours * 3600;
    set_setting("clock_offset", std::to_string(offset));
    refresh_priorities(true);
    auto escalated = sla_check();
    alarm_check();
    send_reminders();
    dispatch();
    return {{"offset_hours", round_to(offset / 3600, 2)}, {"escalated", escalated}};
}

// static structures: graph, trie, category -> office map
void Engine::build_static() {
    for (auto& [u, v] : campus::WALKWAYS) graph.add_edge(u, v, campus::walk_distance(u, v));
    for (auto& c : campus::CATEGORIES) category_office.put(c.key, c.office);
    for (auto& t : campus::teams()) {
        auto* lst = office_teams.find(t.office);
        if (!lst) { office_teams.put(t.office, {}); lst = office_teams.find(t.office); }
        lst->push_back(t.id);
    }
    for (auto& loc : campus::all_locations()) {
        trie.insert(loc.label);
        location_lookup.put(loc.label, {loc.building, loc.spot});
    }
}

// load everything from the database into memory
void Engine::load() {
    std::lock_guard<std::recursive_mutex> g(mtx);
    try { offset = std::stod(setting("clock_offset", "0")); } catch (...) { offset = 0; }
    tickets = dsa::HashMap<string, TicketPtr>(64);
    open_index = dsa::HashMap<string, string>(64);
    keywords = dsa::HashMap<string, dsa::HashMap<string, bool>>(256);
    timelines = dsa::HashMap<string, dsa::DoublyLinkedList<json>>(64);
    undo_stacks = dsa::HashMap<long long, dsa::Stack<json>>();
    notifications = dsa::Queue<json>();
    deadline_heap = dsa::MinHeap<double, string>();
    office_heaps = dsa::HashMap<string, dsa::MaxHeap>();
    for (auto& o : campus::OFFICES) office_heaps.put(o, dsa::MaxHeap());
    reporters = dsa::HashMap<string, dsa::HashMap<long long, bool>>(64);

    std::vector<TicketPtr> all;
    for (auto& r : db.query("SELECT * FROM tickets ORDER BY num")) {
        TicketPtr t = Ticket::from_row(r);
        tickets.put(t->id, t);
        timelines.put(t->id, {});
        reporters.put(t->id, dsa::HashMap<long long, bool>(4));
        index_keywords(*t);
        all.push_back(t);
    }
    for (auto& h : db.query("SELECT * FROM history ORDER BY created_at, id"))
        if (auto* tl = timelines.find(h["ticket_id"].get<string>())) tl->append(h);
    for (auto& r : db.query("SELECT ticket_id, user_id FROM reports"))
        if (auto* m = reporters.find(r["ticket_id"].get<string>())) m->put(r["user_id"].get<long long>(), true);

    double n = now();
    dsa::HashMap<string, std::vector<std::pair<string, double>>> per_office;
    for (auto& t : all) {
        if (!t->is_open()) continue;
        open_index.put(t->dup_key(), t->id);
        deadline_heap.push(t->deadline, t->id);
        t->priority = compute_priority(*t, n);
        auto* lst = per_office.find(t->office);
        if (!lst) { per_office.put(t->office, {}); lst = per_office.find(t->office); }
        lst->push_back({t->id, t->priority});
    }
    for (auto& o : campus::OFFICES) office_heaps.find(o)->build(per_office.get(o));   // bottom-up O(n)
    by_created = dsa::merge_sort(all, [](const TicketPtr& a, const TicketPtr& b) { return a->created_at < b->created_at; });
    last_rebuild = n;
    next_num = 1001;
    for (auto& t : all) next_num = std::max(next_num, t->num + 1);
}

// P = 10*S + 3*min(R,10) + min(H,48)/2 + 5*C   (Section 7.3 of the proposal)
double Engine::compute_priority(const Ticket& t, double n) const {
    double hours = std::max(0.0, (n - t.created_at) / 3600);
    const campus::Node* b = campus::building(t.building);
    int crit = b && b->critical ? 1 : 0;
    return round_to(10 * t.severity + 3 * std::min(t.report_count, 10) + std::min(hours, 48.0) / 2 + 5 * crit, 1);
}

// lower-case words of 3+ letters, "Wi-Fi" -> "wifi", stop words removed
std::vector<string> Engine::words(const string& text) {
    string low = to_lower(text), joined;
    for (size_t i = 0; i < low.size(); ++i) {
        bool inner_dash = low[i] == '-' && i > 0 && i + 1 < low.size() && std::isalnum((unsigned char)low[i - 1]) &&
                          std::isalnum((unsigned char)low[i + 1]);
        if (!inner_dash) joined.push_back(low[i]);
    }
    std::vector<string> out;
    string cur;
    auto flush = [&] { if (cur.size() >= 3 && !stopwords().contains(cur)) out.push_back(cur); cur.clear(); };
    for (char c : joined) {
        if ((unsigned char)c < 128 && std::isalnum((unsigned char)c)) cur.push_back(c); else flush();
    }
    flush();
    return out;
}

void Engine::index_keywords(const Ticket& t) {
    const campus::Category* c = campus::category(t.category);
    string text = t.id + " " + t.description + " " + t.location() + " " + (c ? c->label : "") + " " + t.office;
    for (auto& w : words(text)) {
        auto* s = keywords.find(w);
        if (!s) { keywords.put(w, dsa::HashMap<string, bool>(8)); s = keywords.find(w); }
        s->put(t.id, true);
    }
}

void Engine::save(const Ticket& t) {
    string sql = "UPDATE tickets SET ";
    json row = t.to_row(), args = json::array();
    for (size_t i = 1; i < row.size(); ++i) { sql += string(i > 1 ? ", " : "") + COLUMNS[i] + "=?"; args.push_back(row[i]); }
    args.push_back(t.id);
    db.exec(sql + " WHERE id=?", args);
}

json Engine::history(Ticket& t, const string& kind, const string& status, const string& note, const User* actor,
                     std::optional<double> at) {
    double when = at ? *at : now();
    json actor_id = actor ? json(actor->id) : json();
    string actor_name = actor ? actor->name : "System";
    db.exec("INSERT INTO history(ticket_id,kind,status,note,actor_id,actor_name,created_at) VALUES(?,?,?,?,?,?,?)",
            {t.id, kind, status, note, actor_id, actor_name, when});
    json e = {{"id", db.last_id()}, {"ticket_id", t.id}, {"kind", kind}, {"status", status}, {"note", note},
              {"actor_id", actor_id}, {"actor_name", actor_name}, {"created_at", when}};
    timelines.find(t.id)->append(e);
    return e;
}

// Enqueue an alert; delivered in FIFO order by dispatch().
void Engine::notify(const string& kind, const string& to, const string& ticket_id, const string& msg, const string& level) {
    notifications.enqueue({{"kind", kind}, {"to", to}, {"ticket", ticket_id.empty() ? json() : json(ticket_id)},
                           {"msg", msg}, {"level", level}, {"at", now()}});
}

int Engine::dispatch() {
    std::lock_guard<std::recursive_mutex> g(mtx);
    int n = 0;
    json m;
    while (notifications.dequeue(m)) {
        db.exec("INSERT INTO notifications(recipient_kind,recipient,ticket_id,message,level,created_at) VALUES(?,?,?,?,?,?)",
                {m["kind"], m["to"], m["ticket"], m["msg"], m["level"], m["at"]});
        ++n;
    }
    if (n) dsa::trace("Queue", "dequeue × " + N(n), "O(1) each", "Notifications delivered first-in, first-out");
    return n;
}

dsa::Graph::Nearest Engine::route(const string& building, const string& office, bool record) const {
    return graph.nearest(building, office_teams.get(office), record);
}

void Engine::heap_add(Ticket& t) {
    t.priority = compute_priority(t, now());
    office_heaps.find(t.office)->push(t.id, t.priority);
}

std::vector<std::pair<string, bool>> Engine::reporter_names(const Ticket& t) {
    std::vector<std::pair<string, bool>> out;
    for (auto& r : db.query("SELECT u.name, r.anonymous FROM reports r JOIN users u ON u.id=r.user_id "
                            "WHERE r.ticket_id=? ORDER BY r.created_at", {t.id}))
        out.push_back({r["name"].get<string>(), r["anonymous"].get<long long>() != 0});
    return out;
}

TicketPtr Engine::get(const string& id) const {
    const TicketPtr* t = tickets.find(id);
    if (!t) throw EngineError("Ticket not found.");
    return *t;
}

// ---------------------------------------------------------------------------
// 1. submit a report (Listing 1 of the proposal)
// ---------------------------------------------------------------------------
json Engine::check_duplicate(const string& building, const string& spot, const string& category) const {
    const string* tid = open_index.find(building + "|" + spot + "|" + category);
    if (!tid) return nullptr;
    TicketPtr t = tickets.get(*tid);
    return {{"id", t->id}, {"reports", t->report_count}, {"status", t->status}};
}

json Engine::submit(const User& u, const string& category, const string& building, const string& spot, int severity,
                    string description, bool anonymous, std::optional<double> at) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    const campus::Category* cat = campus::category(category);
    if (!cat) throw EngineError("Choose a valid problem type.");
    if (!campus::has_spot(building, spot)) throw EngineError("Choose a valid location.");
    if (severity < 1 || severity > 4) throw EngineError("Choose a valid severity.");
    description = trim(description);
    if (description.size() < 10) throw EngineError("Describe the problem in at least 10 characters.");
    if (description.size() > 1000) throw EngineError("Keep the description to 1,000 characters or fewer.");
    double n = at ? *at : now();

    string key = building + "|" + spot + "|" + category;
    const string* existing = open_index.find(key);                            // hash map, O(1)
    dsa::trace("HashMap", "open_index.find(\"" + key + "\")", "O(1)",
               existing ? "Same problem already open here: " + *existing + ", so this report is merged" : "No open duplicate at this spot");
    if (existing) return me_too(u, *existing, description, anonymous, n);

    string tid = "CP-" + std::to_string(next_num);
    string office = category_office.get(category);                            // hash map, O(1)
    dsa::trace("HashMap", "category_office.get(\"" + category + "\")", "O(1)", "Category decides the office: " + office);
    auto r = route(building, office);                                         // Dijkstra
    dsa::trace("Dijkstra", "nearest(" + building + ", " + office + " teams)", "O((V+E) log V)",
               "Shortest walk over V = " + N(graph.nodes().size()) + " campus places, using our MinHeap: " +
               campus::node_name(r.target) + ", " + N((size_t)r.distance) + " m");    double sla = campus::sla_hours(severity) * 3600.0;
    auto t = std::make_shared<Ticket>();
    t->id = tid; t->num = next_num; t->category = category; t->building = building; t->spot = spot;
    t->severity = severity; t->description = description; t->status = "Open"; t->office = office;
    t->team = r.target; t->team_distance = (int)r.distance; t->route = json(r.path).dump(); t->level = 1;
    t->created_at = n; t->due_at = n + sla; t->deadline = n + sla; t->updated_at = n;
    t->reporter_id = u.id; t->anonymous = anonymous; t->report_count = 1;
    ++next_num;

    string cols, marks;
    for (size_t i = 0; i < 25; ++i) { cols += string(i ? "," : "") + COLUMNS[i]; marks += i ? ",?" : "?"; }
    db.exec("INSERT INTO tickets(" + cols + ") VALUES(" + marks + ")", t->to_row());
    db.exec("INSERT INTO reports(ticket_id,user_id,anonymous,note,created_at) VALUES(?,?,?,?,?)",
            {tid, u.id, anonymous ? 1 : 0, description, n});
    tickets.put(tid, t);                                                       // hash map store
    dsa::trace("HashMap", "tickets.put(\"" + tid + "\")", "O(1)", "Ticket stored by ID, " + N(tickets.size()) + " tickets in the table");    open_index.put(key, tid);                                                  // duplicate index
    timelines.put(tid, {});
    reporters.put(tid, dsa::HashMap<long long, bool>(4));
    reporters.find(tid)->put(u.id, true);
    index_keywords(*t);
    heap_add(*t);                                                              // max-heap, O(log n)
    deadline_heap.push(t->deadline, tid);                                      // min-heap, O(log n)
    dsa::trace("HashMap", "keyword index ← words", "O(w)", "Description words indexed so search finds it");
    dsa::trace("MaxHeap", "push(" + tid + ", priority " + fmt1(t->priority) + ")", "O(log n)",
               office + " work queue, n = " + N(office_heaps.find(office)->size()));
    dsa::trace("MinHeap", "push(deadline, " + tid + ")", "O(log n)",
               "SLA deadline heap, earliest on top, n = " + N(deadline_heap.size()));
    by_created.push_back(t);                                                   // newest is always last: stays sorted
    string team = campus::node_name(t->team);
    history(*t, "created", "Open", "Reported by " + (anonymous ? string("Anonymous student") : u.name), &u, n);
    history(*t, "routed", "Open", "Routed to " + office + " · " + team + " (" + std::to_string(t->team_distance) +
            " m away). Due in " + std::to_string(campus::sla_hours(severity)) + " h.", nullptr, n);
    notify("office", office, tid, "New " + to_lower(campus::severity_label(severity)) + "-severity ticket " + tid + ": " + cat->label +
           " at " + t->location(), severity == 4 ? "danger" : "info");
    notify("user", std::to_string(u.id), tid, "Ticket " + tid + " was sent to " + office + " (" + team + ").", "success");
    dsa::trace("Doubly linked list", "timeline.push_back × 2", "O(1)", "History: reported, routed");
    dsa::trace("Queue", "enqueue × 2", "O(1)", "Notifications to the office and to you, delivered in FIFO order");
    return {{"id", tid}, {"merged", false}, {"office", office}, {"team", team}, {"distance", t->team_distance},
            {"priority", t->priority}, {"due_hours", campus::sla_hours(severity)}};
}

json Engine::me_too(const User& u, const string& id, const string& note, bool anonymous, std::optional<double> at) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    TicketPtr t = get(id);
    if (!t->is_open()) throw EngineError("This ticket is no longer open.");
    double n = at ? *at : now();
    auto* reps = reporters.find(t->id);
    dsa::trace("HashMap", "reporters[" + t->id + "].contains(you)", "O(1)", reps->contains(u.id) ? "You already reported it" : "New reporter");
    if (reps->contains(u.id)) return {{"id", t->id}, {"merged", true}, {"already", true}, {"reports", t->report_count}};
    reps->put(u.id, true);
    t->report_count += 1;
    t->updated_at = n;
    db.exec("INSERT INTO reports(ticket_id,user_id,anonymous,note,created_at) VALUES(?,?,?,?,?)",
            {t->id, u.id, anonymous ? 1 : 0, note.empty() ? json() : json(note), n});
    double old = t->priority;
    t->priority = compute_priority(*t, n);
    office_heaps.find(t->office)->update_key(t->id, t->priority);             // O(log n) via position map
    dsa::trace("MaxHeap", "update_key(" + t->id + ")", "O(log n)",
               "More students = higher priority: " + fmt1(old) + " → " + fmt1(t->priority) + ", found through the position map");    history(*t, "merged", t->status, "Duplicate report merged (now " + std::to_string(t->report_count) +
            " students). Priority " + fmt1(old) + " → " + fmt1(t->priority), nullptr, n);
    save(*t);
    if (t->report_count == 3 || t->report_count == 5 || t->report_count == 10)
        notify("office", t->office, t->id, t->id + " has now been reported by " + std::to_string(t->report_count) + " students.", "warn");
    notify("user", std::to_string(u.id), t->id, "Your report was added to " + t->id + " (" +
           std::to_string(t->report_count) + " students reported it).", "success");
    return {{"id", t->id}, {"merged", true}, {"already", false}, {"reports", t->report_count}, {"office", t->office},
            {"team", campus::node_name(t->team)}, {"distance", t->team_distance}, {"priority", t->priority}};
}

// ---------------------------------------------------------------------------
// 2. office staff: queue, status updates, undo
// ---------------------------------------------------------------------------
std::vector<TicketPtr> Engine::queue_for(const string& office) const {
    std::vector<TicketPtr> out;
    const dsa::MaxHeap* h = office_heaps.find(office);
    if (h) for (auto& [tid, p] : h->ordered()) out.push_back(tickets.get(tid));
    return out;
}

string Engine::take_next(const User& staff) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    dsa::trace("MaxHeap", "top of " + staff.office + " queue", "O(1)", "The most urgent ticket is always at index 0");
    for (auto& t : queue_for(staff.office))
        if (t->status == "Open" || t->status == "Reopened") {
            update_status(staff, t->id, "Assigned", "Picked from the top of the priority queue");
            return t->id;
        }
    throw EngineError("There are no unassigned tickets in your queue.");
}

TicketPtr Engine::update_status(const User& staff, const string& id, const string& st, const string& note) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    TicketPtr t = get(id);
    if (staff.role == "staff" && t->office != staff.office) throw EngineError("This ticket belongs to another office.");
    if (!allowed_transition(t->status, st)) throw EngineError("You can't change the status from " + t->status + " to " + st + ".");
    dsa::trace("HashMap", "tickets.find(\"" + id + "\")", "O(1)", t->status + " → " + st);
    double n = now();
    json snap = {{"id", t->id}, {"status", t->status}, {"assigned_to", opt(t->assigned_to)}, {"resolved_at", opt(t->resolved_at)}};
    t->status = st;
    t->updated_at = n;
    if (st == "Assigned") t->assigned_to = staff.id;
    if (st == "Resolved") {
        t->resolved_at = n;
        office_heaps.find(t->office)->remove(t->id);                         // leaves the work queue
        dsa::trace("MaxHeap", "remove(" + t->id + ")", "O(log n)", "Resolved, so it leaves the " + t->office + " queue (position map finds it)");        if (open_index.get(t->dup_key()) == t->id) open_index.remove(t->dup_key());
        notify("user", std::to_string(t->reporter_id), t->id, t->id + " is marked as resolved. Confirm the fix or reopen the ticket.", "success");
        for (long long uid : reporters.find(t->id)->keys())
            if (uid != t->reporter_id)
                notify("user", std::to_string(uid), t->id, t->id + ", which you also reported, was resolved.", "success");
    }
    json e = history(*t, "status", st, note.empty() ? "Status changed to " + st : note, &staff, n);
    snap["history_id"] = e["id"];
    auto* stack = undo_stacks.find(staff.id);
    if (!stack) { undo_stacks.put(staff.id, dsa::Stack<json>(20)); stack = undo_stacks.find(staff.id); }
    stack->push(snap);                                                        // undo stack, O(1)
    dsa::trace("Stack", "push(previous state)", "O(1)", "Undo stack, depth " + N(stack->size()) + " (last in, first out)");    save(*t);
    return t;
}

TicketPtr Engine::undo(const User& staff) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    auto* stack = undo_stacks.find(staff.id);
    json snap;
    if (!stack || !stack->pop(snap)) throw EngineError("There are no changes to undo.");     // last change undone first
    dsa::trace("Stack", "pop()", "O(1)", "The latest change is undone first (LIFO)");    TicketPtr t = get(snap["id"].get<string>());
    if (t->status == "Closed") throw EngineError("The student has already closed this ticket.");
    bool was_out = !t->is_open();
    t->status = snap["status"].get<string>();
    t->assigned_to = snap["assigned_to"].is_null() ? std::nullopt : std::optional<long long>(snap["assigned_to"].get<long long>());
    t->resolved_at = snap["resolved_at"].is_null() ? std::nullopt : std::optional<double>(snap["resolved_at"].get<double>());
    t->updated_at = now();
    if (was_out && t->is_open()) {                                            // back into the work queue
        dsa::trace("MaxHeap", "push(" + t->id + ")", "O(log n)", "Back into the work queue");
        heap_add(*t);
        if (!open_index.contains(t->dup_key())) open_index.put(t->dup_key(), t->id);
        deadline_heap.push(t->deadline, t->id);
    }
    history(*t, "undo", t->status, "Undo: status reverted to " + t->status, &staff);
    save(*t);
    return t;
}

std::vector<json> Engine::undo_depth(long long staff_id) const {
    const auto* s = undo_stacks.find(staff_id);
    return s ? s->to_list() : std::vector<json>{};
}

// ---------------------------------------------------------------------------
// 3. students: confirm / reopen / rate
// ---------------------------------------------------------------------------
TicketPtr Engine::confirm(const User& u, const string& id, int rating, const string& feedback) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    TicketPtr t = get(id);
    if (!reporters.find(t->id)->contains(u.id)) throw EngineError("Only students who reported this ticket can confirm the fix.");
    if (t->status != "Resolved") throw EngineError("Only resolved tickets can be confirmed.");
    if (rating < 1 || rating > 5) throw EngineError("Choose a rating from 1 to 5.");
    t->status = "Closed"; t->rating = rating; t->feedback = trim(feedback).substr(0, 500);
    t->closed_at = t->updated_at = now();
    history(*t, "closed", "Closed", "Fix confirmed by student · rated " + std::to_string(rating) + "/5" +
            (t->feedback.empty() ? "" : " · “" + t->feedback + "”"), &u);
    notify("office", t->office, t->id, t->id + " confirmed fixed · rated " + std::to_string(rating) + "/5", "success");
    save(*t);
    return t;
}

TicketPtr Engine::reopen(const User& u, const string& id, const string& reason) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    TicketPtr t = get(id);
    if (!reporters.find(t->id)->contains(u.id)) throw EngineError("Only students who reported this ticket can reopen it.");
    if (t->status != "Resolved") throw EngineError("Only resolved tickets can be reopened.");
    double n = now();
    t->status = "Reopened"; t->resolved_at.reset(); t->updated_at = n;
    t->deadline = t->due_at = n + campus::sla_hours(t->severity) * 3600.0;
    heap_add(*t);
    deadline_heap.push(t->deadline, t->id);
    dsa::trace("HashMap", "reporters[" + t->id + "].contains(you)", "O(1)", "Only a reporter may reopen");
    dsa::trace("MaxHeap", "push(" + t->id + ")", "O(log n)", "Reopened: back in the " + t->office + " queue");
    dsa::trace("MinHeap", "push(new deadline)", "O(log n)", "A fresh SLA deadline");
    if (!open_index.contains(t->dup_key())) open_index.put(t->dup_key(), t->id);
    string r = trim(reason);
    history(*t, "reopened", "Reopened", "Reopened by student: " + (r.empty() ? string("not fixed") : r.substr(0, 300)), &u);
    notify("office", t->office, t->id, t->id + " was reopened by the student.", "danger");
    save(*t);
    return t;
}

// ---------------------------------------------------------------------------
// 4. faculty monitor: escalate, reassign
// ---------------------------------------------------------------------------
TicketPtr Engine::escalate(const User& m, const string& id, const string& note) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    TicketPtr t = get(id);
    if (!t->is_open()) throw EngineError("This ticket isn't open.");
    if (t->level >= campus::MAX_LEVEL) throw EngineError("This ticket is already with the Rector, the highest level.");
    t->level += 1;
    string by = m.role == "rector" ? "the Rector" : "the faculty monitor";
    dsa::trace("HashMap", "tickets.find(\"" + id + "\")", "O(1)", "Level " + N(t->level - 1) + " → " + N(t->level));
    dsa::trace("Queue", "enqueue(alert)", "O(1)", "Office (and Rector at level 4) notified in order");
    history(*t, "escalated", t->status, "Manually escalated to level " + std::to_string(t->level) + " (" +
            campus::level_label(t->level) + ")" + (note.empty() ? "" : ": " + note), &m);
    notify("office", t->office, t->id, t->id + " escalated to " + campus::level_label(t->level) + " by " + by + ".", "danger");
    if (t->level == campus::MAX_LEVEL)
        notify("role", "rector", t->id, "Escalated to you: " + t->id + " (" + campus::category(t->category)->label + ", " +
               t->location() + ", " + t->office + ")" + (note.empty() ? "" : ": " + note), "danger");
    save(*t);
    return t;
}

TicketPtr Engine::reassign(const User& m, const string& id, const string& office) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    TicketPtr t = get(id);
    if (!campus::is_office(office)) throw EngineError("Choose a valid office.");
    if (office == t->office) throw EngineError("This ticket is already with that office.");
    if (t->is_open()) office_heaps.find(t->office)->remove(t->id);
    string old = t->office;
    t->office = office;
    auto r = route(t->building, office);
    t->team = r.target; t->team_distance = (int)r.distance; t->route = json(r.path).dump();
    t->assigned_to.reset();
    dsa::trace("MaxHeap", "remove + push", "O(log n)", "Moves from the " + old + " queue to the " + office + " queue");
    dsa::trace("Dijkstra", "nearest(" + t->building + ", " + office + " teams)", "O((V+E) log V)", "New nearest team: " + campus::node_name(r.target));
    if (t->is_open()) {
        if (t->status == "Assigned") t->status = "Open";
        heap_add(*t);
    }
    history(*t, "reassigned", t->status, "Reassigned from " + old + " to " + office + " · " + campus::node_name(t->team) +
            " (" + std::to_string(t->team_distance) + " m)", &m);
    notify("office", office, t->id, t->id + " was reassigned to your office by the faculty monitor.", "warn");
    save(*t);
    return t;
}

// ---------------------------------------------------------------------------
// 5. background jobs: SLA escalation (Listing 2) and hourly refresh
// ---------------------------------------------------------------------------
std::vector<string> Engine::sla_check() {
    std::lock_guard<std::recursive_mutex> g(mtx);
    double n = now();
    std::vector<string> escalated;
    while (!deadline_heap.empty() && deadline_heap.peek().first <= n) {      // only overdue entries are touched
        auto [d, tid] = deadline_heap.pop();
        const TicketPtr* tp = tickets.find(tid);
        if (!tp || !(*tp)->is_open() || (*tp)->deadline != d) continue;      // lazy deletion
        Ticket& t = **tp;
        t.deadline = n + campus::sla_hours(t.severity) * 3600.0;
        deadline_heap.push(t.deadline, tid);
        if (t.level >= campus::MAX_LEVEL) { save(t); continue; }
        t.level += 1;
        history(t, "escalated", t.status, "Deadline missed by " + fmt1((n - t.due_at) / 3600) + " h. Escalated to level " +
                std::to_string(t.level) + " (" + campus::level_label(t.level) + ")", nullptr);
        string what = tid + " (" + campus::category(t.category)->label + ", " + t.location() + ", " + t.office + ")";
        if (t.level == 2)
            notify("office", t.office, tid, tid + " is overdue and has been escalated to the head of " + t.office + ".", "danger");
        else if (t.level == 3)
            notify("role", "monitor", tid, "Escalated to level 3: " + what + " is still unresolved.", "danger");
        else {
            notify("role", "rector", tid, "Escalated to you: " + what + " missed three deadlines and is " +
                   fmt1((n - t.due_at) / 3600) + " h overdue.", "danger");
            notify("office", t.office, tid, tid + " missed three deadlines and has been escalated to the Rector.", "danger");
            notify("role", "monitor", tid, "Escalated to level 4: " + what + " is now with the Rector.", "danger");
        }
        save(t);
        escalated.push_back(tid);
    }
    dsa::trace("MinHeap", "peek / pop while overdue", "O(k log n)",
               "Only the top of the deadline heap is checked: " + N(escalated.size()) + " escalated, n = " + N(deadline_heap.size()));
    return escalated;
}

// Waiting time raises priority, so rebuild each office heap (O(n) bottom-up).
bool Engine::refresh_priorities(bool force) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    double n = now();
    if (!force && n - last_rebuild < 3600) return false;
    dsa::HashMap<string, std::vector<std::pair<string, double>>> per_office;
    tickets.for_each([&](const string&, const TicketPtr& t) {
        if (!t->is_open()) return;
        t->priority = compute_priority(*t, n);
        auto* lst = per_office.find(t->office);
        if (!lst) { per_office.put(t->office, {}); lst = per_office.find(t->office); }
        lst->push_back({t->id, t->priority});
    });
    for (auto& o : campus::OFFICES) office_heaps.find(o)->build(per_office.get(o));
    last_rebuild = n;
    return true;
}

void Engine::tick() {
    std::lock_guard<std::recursive_mutex> g(mtx);
    refresh_priorities();
    sla_check();
    alarm_check();
    send_reminders();
    dispatch();
}

int Engine::alarm_check() {
    std::lock_guard<std::recursive_mutex> g(mtx);
    double n = now();
    int raised = 0;
    tickets.for_each([&](const string& id, const TicketPtr& t) {
        if (!t->is_open()) return;
        double age = (n - t->created_at) / 3600;
        if (age < ALARM_HOURS) return;
        int days = (int)(age / 24), last = std::stoi(setting("alarm:" + id, "0"));
        if (days <= last) return;
        string span = days == 1 ? "24 hours" : std::to_string(days) + " days";
        history(*t, "alarm", t->status, "24-hour alarm raised at " + t->office + ": unresolved for " + span, nullptr);
        notify("office", t->office, id, "Alarm: " + id + " (" + campus::category(t->category)->label + ", " + t->location() +
               ") has been unresolved for " + span + ". Please resolve it as soon as possible.", "danger");
        set_setting("alarm:" + id, std::to_string(days));
        ++raised;
    });
    return raised;
}

json Engine::alarms(const string& office) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    double n = now();
    std::vector<TicketPtr> list;
    tickets.for_each([&](const string&, const TicketPtr& t) {
        if (t->is_open() && (office.empty() || t->office == office) && (n - t->created_at) / 3600 >= ALARM_HOURS) list.push_back(t);
    });
    list = dsa::merge_sort(list, [](const TicketPtr& a, const TicketPtr& b) { return a->created_at < b->created_at; });
    dsa::trace("Merge sort", "alarms by age", "O(n log n)", N(list.size()) + " issues open for over 24 hours, oldest first");
    json out = json::array();
    for (auto& t : list) {
        json s = summary(*t);
        double ack = std::stod(setting("ack:" + t->id, "-1e18"));
        s["age_h"] = round_to((n - t->created_at) / 3600, 1);
        s["acked"] = n - ack < ALARM_SNOOZE_H * 3600;
        s["acked_until"] = ack + ALARM_SNOOZE_H * 3600;
        out.push_back(s);
    }
    return out;
}

int Engine::ack_alarms(const User& staff) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    double n = now();
    int c = 0;
    tickets.for_each([&](const string& id, const TicketPtr& t) {
        if (!t->is_open() || t->office != staff.office || (n - t->created_at) / 3600 < ALARM_HOURS) return;
        if (n - std::stod(setting("ack:" + id, "-1e18")) < ALARM_SNOOZE_H * 3600) return;
        set_setting("ack:" + id, std::to_string(n));
        history(*t, "alarm", t->status, "Alarm acknowledged by " + staff.name + ". It will sound again in 1 hour if still unresolved.", &staff);
        ++c;
    });
    return c;
}

// ---------------------------------------------------------------------------
// 5b. oversight: department workload, escalating reminders, the Rector's view
// ---------------------------------------------------------------------------
namespace {
string hours_text(double h) {
    if (h < 1) return std::to_string((int)std::lround(h * 60)) + " min";
    if (h < 48) return fmt1(round_to(h, h < 10 ? 1 : 0)) + " h";
    return std::to_string((int)(h / 24)) + " d " + std::to_string((int)std::fmod(h, 24.0)) + " h";
}
}  // namespace

Engine::OfficeLoad Engine::office_load(const string& office, double n) {
    OfficeLoad L;
    tickets.for_each([&](const string&, const TicketPtr& t) {
        if (t->office != office) return;
        if (t->status == "Resolved") ++L.waiting_confirm;
        if (!t->is_open()) return;
        ++L.open;
        L.top_level = std::max(L.top_level, t->level);
        if (t->level >= campus::MAX_LEVEL) ++L.at_rector;
        if (n > t->due_at) { ++L.overdue; L.oldest_overdue = std::max(L.oldest_overdue, (n - t->due_at) / 3600); }
        else if (t->due_at - n <= 6 * 3600) ++L.due_soon;
    });
    return L;
}

// Automatic reminders to each office. The more is overdue, the more often they come:
//   nothing overdue -> every 12 h, something overdue -> every 4 h, 3+ overdue or monitor/Rector involved -> every 2 h.
// When work piles up (3+ overdue) the Rector and the faculty monitor are told as well, at most twice a day.
int Engine::send_reminders() {
    std::lock_guard<std::recursive_mutex> g(mtx);
    double n = now();
    int sent = 0;
    for (auto& o : campus::OFFICES) {
        OfficeLoad L = office_load(o, n);
        if (L.open == 0) continue;
        bool severe = L.overdue >= 3 || L.top_level >= 3;
        double every = severe ? 2 : L.overdue > 0 ? 4 : 12;
        double last = std::stod(setting("remind:" + o, "-1e18"));
        if (n - last >= every * 3600) {
            string msg = "Reminder: " + std::to_string(L.open) + " open ticket" + (L.open == 1 ? "" : "s") + " for " + o;
            if (L.overdue) msg += ", " + std::to_string(L.overdue) + " overdue (longest " + hours_text(L.oldest_overdue) + ")";
            if (L.due_soon) msg += ", " + std::to_string(L.due_soon) + " due within 6 h";
            msg += ".";
            if (L.at_rector) msg += " " + std::to_string(L.at_rector) + (L.at_rector == 1 ? " has" : " have") + " been escalated to the Rector.";
            else if (L.top_level >= 3) msg += " The faculty monitor has been notified.";
            notify("office", o, "", msg, severe ? "danger" : (L.overdue || L.due_soon) ? "warn" : "info");
            set_setting("remind:" + o, std::to_string(n));
            ++sent;
        }
        if (L.overdue >= 3 && n - std::stod(setting("pileup:" + o, "-1e18")) >= 12 * 3600) {
            string msg = o + " has " + std::to_string(L.overdue) + " overdue tickets out of " + std::to_string(L.open) +
                         " open. The longest delay is " + hours_text(L.oldest_overdue) + ". The office has been reminded.";
            notify("role", "rector", "", msg, "warn");
            notify("role", "monitor", "", msg, "warn");
            set_setting("pileup:" + o, std::to_string(n));
        }
    }
    return sent;
}

// A reminder sent by hand from the Rector or the faculty monitor.
json Engine::remind(const User& from, const string& office, const string& note) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    if (!campus::is_office(office)) throw EngineError("Choose a valid office.");
    double n = now();
    if (n - std::stod(setting("manual:" + office, "-1e18")) < 10 * 60)
        throw EngineError(office + " was reminded less than 10 minutes ago.");
    OfficeLoad L = office_load(office, n);
    string who = from.role == "rector" ? "the Rector" : from.name + " (faculty monitor)";
    string msg = "Reminder from " + who + ": " + std::to_string(L.open) + " open, " + std::to_string(L.overdue) + " overdue";
    if (L.overdue) msg += " (longest " + hours_text(L.oldest_overdue) + ")";
    msg += ". Please update or resolve these tickets.";
    if (!trim(note).empty()) msg += " Note: " + trim(note).substr(0, 200);
    notify("office", office, "", msg, "danger");
    set_setting("manual:" + office, std::to_string(n));
    dispatch();
    return {{"office", office}, {"open", L.open}, {"overdue", L.overdue}, {"message", msg}};
}

// Everything leadership needs to see whether problems are really being solved, per department.
json Engine::oversight() {
    std::lock_guard<std::recursive_mutex> g(mtx);
    double n = now(), day = 86400;
    struct Agg { int resolved = 0, on_time = 0, reopened = 0, confirmed = 0, rated = 0, rating_sum = 0; double fix_h = 0, oldest_open = 0; };
    dsa::HashMap<string, Agg> agg;
    for (auto& o : campus::OFFICES) agg.put(o, Agg{});
    std::vector<TicketPtr> delays;
    int open = 0, overdue = 0, at_rector = 0, at_monitor = 0, waiting = 0, unconfirmed = 0;
    double overdue_h = 0;
    tickets.for_each([&](const string&, const TicketPtr& t) {
        Agg* a = agg.find(t->office);
        if (!a) return;
        if (t->is_open()) {
            ++open;
            a->oldest_open = std::max(a->oldest_open, (n - t->created_at) / 3600);
            if (t->level >= campus::MAX_LEVEL) ++at_rector; else if (t->level == 3) ++at_monitor;
            if (n > t->due_at) { ++overdue; overdue_h += (n - t->due_at) / 3600; waiting += t->report_count; delays.push_back(t); }
            if (t->status == "Reopened") ++a->reopened;
        }
        if (t->status == "Resolved") ++unconfirmed;
        if (t->resolved_at && n - *t->resolved_at <= 30 * day) {
            ++a->resolved; a->fix_h += (*t->resolved_at - t->created_at) / 3600;
            if (*t->resolved_at <= t->due_at) ++a->on_time;
            if (t->status == "Closed") ++a->confirmed;
        }
        if (t->rating) { ++a->rated; a->rating_sum += *t->rating; }
    });
    delays = dsa::merge_sort(delays, [](const TicketPtr& a, const TicketPtr& b) { return a->due_at < b->due_at; });
    dsa::trace("HashMap", "aggregate per office", "O(n)", "Open, overdue, fix time and ratings counted in one pass");
    dsa::trace("Merge sort", "sort " + N(delays.size()) + " overdue by deadline", "O(n log n)", "Longest delays first");
    if (delays.size() > 15) delays.resize(15);

    json reminders = db.query("SELECT recipient, message, level, created_at FROM notifications WHERE recipient_kind='office' AND message LIKE 'Reminder%' "
                              "ORDER BY id DESC LIMIT 12");
    json offices = json::array();
    string worst; int worst_over = 0;
    for (auto& o : campus::OFFICES) {
        OfficeLoad L = office_load(o, n);
        const Agg& a = *agg.find(o);
        long long sent7 = db.one("SELECT COUNT(*) AS c FROM notifications WHERE recipient_kind='office' AND recipient=? AND message LIKE 'Reminder%' AND created_at>?",
                                 {o, n - 7 * day})["c"].get<long long>();
        if (L.overdue > worst_over) { worst_over = L.overdue; worst = o; }
        offices.push_back({{"office", o}, {"open", L.open}, {"overdue", L.overdue}, {"due_soon", L.due_soon},
                           {"longest_overdue_h", round_to(L.oldest_overdue, 1)}, {"oldest_open_h", round_to(a.oldest_open, 1)},
                           {"at_rector", L.at_rector}, {"top_level", L.top_level}, {"waiting_confirm", L.waiting_confirm},
                           {"reopened", a.reopened}, {"resolved_30d", a.resolved},
                           {"sla_30d", a.resolved ? (int)std::lround(100.0 * a.on_time / a.resolved) : 100},
                           {"confirmed_30d", a.confirmed},
                           {"avg_fix_h", a.resolved ? round_to(a.fix_h / a.resolved, 1) : 0.0},
                           {"rating", a.rated ? round_to((double)a.rating_sum / a.rated, 1) : 0.0},
                           {"reminders_7d", sent7}, {"over_24h", alarms(o).size()}});
    }
    json d;
    d["now"] = n;
    d["kpi"] = {{"open", open}, {"overdue", overdue}, {"at_rector", at_rector}, {"at_monitor", at_monitor},
                {"students_waiting", waiting}, {"unconfirmed", unconfirmed},
                {"avg_overdue_h", overdue ? round_to(overdue_h / overdue, 1) : 0.0}, {"worst_office", worst}, {"worst_overdue", worst_over}};
    d["offices"] = offices;
    d["delays"] = json::array();
    for (auto& t : delays) { json s = summary(*t); s["overdue_h"] = round_to((n - t->due_at) / 3600, 1); s["age_h"] = round_to((n - t->created_at) / 3600, 1); d["delays"].push_back(s); }
    d["reminders"] = reminders;
    return d;
}

// ---------------------------------------------------------------------------
// 6. search, analytics
// ---------------------------------------------------------------------------
std::vector<TicketPtr> Engine::search(const SearchQuery& sq) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    string q = trim(sq.q);
    std::vector<TicketPtr> pool;
    bool have_pool = false;
    if (!q.empty()) {
        string up = q;
        for (auto& c : up) c = (char)std::toupper((unsigned char)c);
        if (const TicketPtr* direct = tickets.find(up)) { pool = {*direct}; dsa::trace("HashMap", "tickets.find(\"" + up + "\")", "O(1)", "Exact ticket ID"); }
        else {
            std::optional<dsa::HashMap<string, bool>> ids;
            for (auto& w : words(q)) {
                dsa::HashMap<string, bool> found;
                if (const auto* s = keywords.find(w)) s->for_each([&](const string& k, const bool&) { found.put(k, true); });
                else                                                             // prefix fallback for partial words
                    keywords.for_each([&](const string& word, const dsa::HashMap<string, bool>& m) {
                        if (word.compare(0, w.size(), w) == 0) m.for_each([&](const string& k, const bool&) { found.put(k, true); });
                    });
                if (!ids) ids = found;
                else {                                                           // intersect the id sets
                    dsa::HashMap<string, bool> inter;
                    ids->for_each([&](const string& k, const bool&) { if (found.contains(k)) inter.put(k, true); });
                    ids = inter;
                }
            }
            if (ids) for (auto& k : ids->keys()) pool.push_back(tickets.get(k));
            dsa::trace("HashMap", "keywords[word] ∩ …", "O(1) per word", "Inverted index: word → ticket IDs, " + N(pool.size()) + " matches");
        }
        have_pool = true;
    }
    if (!have_pool) {
        if (sq.date_from || sq.date_to) {                                       // binary search on the time-sorted list
            double lo = sq.date_from.value_or(-std::numeric_limits<double>::infinity());
            double hi = sq.date_to.value_or(std::numeric_limits<double>::infinity());
            pool = dsa::range_search(by_created, lo, hi, [](const TicketPtr& t) { return t->created_at; });
            dsa::trace("Binary search", "range(from, to)", "O(log n)", "On the time-sorted ticket list, " + N(pool.size()) + " in range");
        } else pool = by_created;
    }
    double n = now();
    std::vector<TicketPtr> out;
    for (auto& t : pool) {
        if (sq.status == "open" && !t->is_open()) continue;
        if (sq.status == "overdue" && !(t->is_open() && n > t->due_at)) continue;
        if (!sq.status.empty() && sq.status != "open" && sq.status != "overdue" && t->status != sq.status) continue;
        if (!sq.category.empty() && t->category != sq.category) continue;
        if (!sq.office.empty() && t->office != sq.office) continue;
        if (!sq.building.empty() && t->building != sq.building) continue;
        if (sq.date_from && t->created_at < *sq.date_from) continue;
        if (sq.date_to && t->created_at > *sq.date_to) continue;
        if (sq.mine_user && !reporters.find(t->id)->contains(*sq.mine_user)) continue;
        if (t->is_open()) t->priority = compute_priority(*t, n);
        out.push_back(t);
    }
    const string& s = sq.sort;
    auto key_less = [&](const TicketPtr& a, const TicketPtr& b) -> bool {
        if (s == "priority") return (a->is_open() ? a->priority : -1) < (b->is_open() ? b->priority : -1);
        if (s == "severity") return a->severity != b->severity ? a->severity < b->severity : a->created_at < b->created_at;
        if (s == "reports") return a->report_count < b->report_count;
        if (s == "due") return a->due_at < b->due_at;
        if (s == "id") return a->num < b->num;
        return a->created_at < b->created_at;
    };
    bool desc = sq.desc;
    out = dsa::merge_sort(out, [&](const TicketPtr& a, const TicketPtr& b) { return desc ? key_less(b, a) : key_less(a, b); });
    dsa::trace("Merge sort", "sort " + N(out.size()) + " by " + sq.sort, "O(n log n)", "Stable sort of the result list");
    if (out.size() > sq.limit) out.resize(sq.limit);
    return out;
}

json Engine::dashboard() {
    std::lock_guard<std::recursive_mutex> g(mtx);
    double n = now(), day = 86400;
    std::vector<TicketPtr> all, open_t, overdue, resolved;
    tickets.for_each([&](const string&, const TicketPtr& t) { all.push_back(t); });
    all = dsa::merge_sort(all, [](const TicketPtr& a, const TicketPtr& b) { return a->num < b->num; });
    double res_hours = 0; int on_time = 0, rated = 0, rating_sum = 0, merged = 0;
    for (auto& t : all) {
        if (t->is_open()) { open_t.push_back(t); if (n > t->due_at) overdue.push_back(t); }
        if (t->resolved_at) { resolved.push_back(t); res_hours += (*t->resolved_at - t->created_at) / 3600;
                              if (*t->resolved_at <= t->due_at) ++on_time; }
        if (t->rating) { ++rated; rating_sum += *t->rating; }
        merged += t->report_count - 1;
    }
    // trend: created per day with two binary searches per day on by_created
    time_t tt = (time_t)n;
    std::tm lt{};
#ifdef _WIN32
    localtime_s(&lt, &tt);
#else
    localtime_r(&tt, &lt);
#endif
    double start_today = n - (lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec);
    auto created = [](const TicketPtr& t) { return t->created_at; };
    json trend = json::array();
    for (int i = 13; i >= 0; --i) {
        double lo = start_today - i * day, hi = start_today - (i - 1) * day;
        size_t a = dsa::lower_bound(by_created, lo, created), b = dsa::lower_bound(by_created, hi, created);
        int res = 0;
        for (auto& t : resolved) if (lo <= *t->resolved_at && *t->resolved_at < hi) ++res;
        trend.push_back({{"day", lo}, {"created", (int)(b - a)}, {"resolved", res}});
    }
    dsa::HashMap<string, int> cat_counts, office_open, office_over, bld_counts;
    dsa::HashMap<int, int> sev_counts;
    for (auto& t : all) {
        cat_counts.put(t->category, cat_counts.get(t->category, 0) + 1);
        bld_counts.put(t->building, bld_counts.get(t->building, 0) + t->report_count);
    }
    int critical = 0, level3 = 0, resolved_7d = 0;
    for (auto& t : open_t) {
        office_open.put(t->office, office_open.get(t->office, 0) + 1);
        sev_counts.put(t->severity, sev_counts.get(t->severity, 0) + 1);
        t->priority = compute_priority(*t, n);
        if (t->severity == 4) ++critical;
        if (t->level == 3) ++level3;
    }
    for (auto& t : overdue) office_over.put(t->office, office_over.get(t->office, 0) + 1);
    for (auto& t : resolved) if (n - *t->resolved_at <= 7 * day) ++resolved_7d;

    // hotspots: top 5 buildings in table order (stable) via a size-5 min-heap
    std::vector<std::pair<string, int>> bpairs;
    for (auto& b : campus::buildings()) if (bld_counts.contains(b.id)) bpairs.push_back({b.id, bld_counts.get(b.id)});
    auto hot = dsa::top_k(bpairs, 5);
    dsa::trace("Binary search", "lower_bound × 28", "O(log n) each", "Reports per day for the 14-day trend");
    dsa::trace("HashMap", "count by category / office / building", "O(n)", "One pass over " + N(all.size()) + " tickets");
    dsa::trace("MinHeap (top-k)", "top_k(buildings, 5)", "O(n log k)", "Problem hotspots: a size-5 heap keeps the largest five");
    std::vector<TicketPtr> esc;
    for (auto& t : open_t) if (t->level >= 2 || n > t->due_at) esc.push_back(t);
    esc = dsa::merge_sort(esc, [](const TicketPtr& a, const TicketPtr& b) {
        return a->level != b->level ? a->level > b->level : a->priority > b->priority; });
    if (esc.size() > 8) esc.resize(8);
    auto urgent = dsa::merge_sort(open_t, [](const TicketPtr& a, const TicketPtr& b) { return a->priority > b->priority; });
    if (urgent.size() > 6) urgent.resize(6);
    std::vector<std::pair<string, int>> cats;
    for (auto& c : campus::CATEGORIES) if (cat_counts.contains(c.key)) cats.push_back({c.key, cat_counts.get(c.key)});
    cats = dsa::merge_sort(cats, [](const std::pair<string, int>& a, const std::pair<string, int>& b) { return a.second > b.second; });

    json d;
    d["now"] = n; d["offset_hours"] = round_to(offset / 3600, 2);
    d["kpi"] = {{"total", all.size()}, {"open", open_t.size()}, {"overdue", overdue.size()}, {"critical", critical},
                {"resolved_7d", resolved_7d},
                {"avg_hours", resolved.empty() ? 0.0 : round_to(res_hours / resolved.size(), 1)},
                {"sla", resolved.empty() ? 100 : (int)std::lround(100.0 * on_time / resolved.size())},
                {"rating", rated ? round_to((double)rating_sum / rated, 2) : 0.0}, {"ratings", rated},
                {"merged", merged}, {"level3", level3}};
    d["trend"] = trend;

    // heatmap: reports in the last 28 days by weekday (Mon..Sun) x time slot, counted with a hash map
    static const int SLOT_START[] = {0, 8, 10, 12, 14, 16, 18};          // slot 0 = night (18:00-08:00)
    dsa::HashMap<int, int> cells;
    int week_now = 0, week_prev = 0;
    for (auto& t : all) {
        double age = n - t->created_at;
        if (age < 0 || age > 28 * day) continue;
        if (age <= 7 * day) ++week_now; else if (age <= 14 * day) ++week_prev;
        time_t ct = (time_t)t->created_at; std::tm c{};
#ifdef _WIN32
        localtime_s(&c, &ct);
#else
        localtime_r(&ct, &c);
#endif
        int wd = (c.tm_wday + 6) % 7, slot = 0;
        for (int k = 6; k >= 1; --k) if (c.tm_hour >= SLOT_START[k]) { slot = k; break; }
        if (c.tm_hour >= 18) slot = 0;
        cells.put(slot * 7 + wd, cells.get(slot * 7 + wd, 0) + t->report_count);
    }
    json heat = json::array();
    for (int r = 1; r <= 6; ++r) {                                         // daytime slots first, night last
        int slot = r == 6 ? 0 : r;
        json row = json::array();
        for (int wd = 0; wd < 7; ++wd) row.push_back(cells.get(slot * 7 + wd, 0));
        heat.push_back(row);
    }
    d["heat"] = heat;
    d["heat_rows"] = {"8-10 am", "10-12", "12-2 pm", "2-4 pm", "4-6 pm", "Evening"};
    d["week"] = {{"now", week_now}, {"prev", week_prev}};

    // campus health score out of 100: SLA compliance, share of open work on time, satisfaction
    double on_time_open = open_t.empty() ? 1.0 : 1.0 - (double)overdue.size() / open_t.size();
    double sla_pct = resolved.empty() ? 100.0 : 100.0 * on_time / resolved.size();
    double sat = rated ? (double)rating_sum / rated / 5.0 : 1.0;
    d["health"] = (int)std::lround(0.5 * sla_pct + 30.0 * on_time_open + 20.0 * sat);
    d["categories"] = json::array();
    for (auto& [k, v] : cats) d["categories"].push_back({{"key", k}, {"label", campus::category(k)->label}, {"count", v}});
    d["offices"] = json::array();
    for (auto& o : campus::OFFICES) d["offices"].push_back({{"office", o}, {"open", office_open.get(o, 0)}, {"overdue", office_over.get(o, 0)}});
    d["severity"] = json::array();
    for (int s : {4, 3, 2, 1}) d["severity"].push_back({{"label", campus::severity_label(s)}, {"count", sev_counts.get(s, 0)}});
    d["hotspots"] = json::array();
    for (auto& [b, c] : hot) d["hotspots"].push_back({{"building", b}, {"name", campus::building(b)->name}, {"count", c}});
    d["escalations"] = json::array();
    for (auto& t : esc) d["escalations"].push_back(summary(*t));
    d["urgent"] = json::array();
    for (auto& t : urgent) d["urgent"].push_back(summary(*t));
    return d;
}

json Engine::activity(int limit, const string& office) {
    std::lock_guard<std::recursive_mutex> g(mtx);
    string sql = "SELECT h.*, t.office FROM history h JOIN tickets t ON t.id=h.ticket_id " +
                 string(office.empty() ? "" : "WHERE t.office=? ") + "ORDER BY h.created_at DESC, h.id DESC LIMIT ?";
    return office.empty() ? db.query(sql, {limit}) : db.query(sql, {office, limit});
}

// ---------------------------------------------------------------------------
// serialisation
// ---------------------------------------------------------------------------
json Engine::summary(const Ticket& t, const User* viewer) {
    double n = now();
    bool hide = t.anonymous && (viewer == nullptr || viewer->role == "staff");
    if (t.anonymous && viewer && viewer->role == "student" && viewer->id != t.reporter_id) hide = true;
    json reporter;
    if (t.reporter_id) { json r = db.one("SELECT name FROM users WHERE id=?", {t.reporter_id}); if (!r.is_null()) reporter = r["name"]; }
    const campus::Category* c = campus::category(t.category);
    return {
        {"id", t.id}, {"num", t.num}, {"category", t.category}, {"category_label", c->label}, {"icon", c->icon},
        {"building", t.building}, {"building_name", campus::building(t.building)->name}, {"spot", t.spot},
        {"location", t.location()}, {"severity", t.severity}, {"severity_label", campus::severity_label(t.severity)},
        {"description", t.description}, {"status", t.status}, {"office", t.office},
        {"team", t.team.empty() ? json() : json(t.team)}, {"team_name", t.team.empty() ? json() : json(campus::node_name(t.team))},
        {"team_distance", t.team_distance}, {"level", t.level}, {"level_label", campus::level_label(t.level)},
        {"created_at", t.created_at}, {"due_at", t.due_at}, {"updated_at", t.updated_at},
        {"resolved_at", opt(t.resolved_at)}, {"closed_at", opt(t.closed_at)},
        {"overdue", t.is_open() && n > t.due_at}, {"due_in_hours", round_to((t.due_at - n) / 3600, 1)},
        {"priority", t.is_open() ? json(compute_priority(t, n)) : json()}, {"reports", t.report_count},
        {"anonymous", t.anonymous}, {"reporter", hide ? json("Anonymous student") : reporter},
        {"rating", opt(t.rating)}, {"feedback", t.feedback.empty() ? json() : json(t.feedback)}, {"is_open", t.is_open()},
    };
}

json Engine::detail(const string& id, const User& viewer) {
    if (const auto* tl = timelines.find(id)) {
        dsa::trace("HashMap", "tickets.find(\"" + id + "\")", "O(1)", "Open the ticket by its ID");
        dsa::trace("Doubly linked list", "walk timeline", "O(n)", N(tl->size()) + " history entries, oldest to newest");
    }
    std::lock_guard<std::recursive_mutex> g(mtx);
    TicketPtr t = get(id);
    json d = summary(*t, &viewer);
    json route_ids = json::parse(t->route.empty() ? "[]" : t->route);
    d["route"] = route_ids;
    d["route_names"] = json::array();
    for (auto& r : route_ids) d["route_names"].push_back(campus::node_name(r.get<string>()));
    d["timeline"] = json::array();
    for (auto& e : timelines.find(t->id)->to_vector()) d["timeline"].push_back(e);   // walk the linked list
    d["is_reporter"] = reporters.find(t->id)->contains(viewer.id);
    d["reporters"] = json::array();
    for (auto& [name, anon] : reporter_names(*t)) {
        if (viewer.role == "monitor" || viewer.role == "rector") d["reporters"].push_back(name + (anon ? " (anonymous)" : ""));
        else d["reporters"].push_back(anon ? "Anonymous student" : name);
    }
    if (t->assigned_to) {
        json r = db.one("SELECT name FROM users WHERE id=?", {*t->assigned_to});
        d["assigned_name"] = r.is_null() ? json() : r["name"];
    }
    return d;
}
