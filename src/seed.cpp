#include "seed.hpp"

#include <algorithm>
#include <cmath>
#include <random>

#include "auth.hpp"

using std::string;
using namespace seed_data;

namespace {

struct Rng {                                     // small helpers on top of std::mt19937
    std::mt19937 g;
    explicit Rng(unsigned s) : g(s) {}
    double uniform(double a, double b) { return std::uniform_real_distribution<double>(a, b)(g); }
    double random() { return uniform(0, 1); }
    size_t index(size_t n) { return std::uniform_int_distribution<size_t>(0, n - 1)(g); }
    template <class T> const T& choice(const std::vector<T>& v) { return v[index(v.size())]; }
    template <class T> T weighted(const std::vector<T>& items, const std::vector<double>& w) {
        std::discrete_distribution<size_t> d(w.begin(), w.end());
        return items[d(g)];
    }
    template <class T> std::vector<T> sample(std::vector<T> v, size_t k) {
        std::shuffle(v.begin(), v.end(), g);
        v.resize(std::min(k, v.size()));
        return v;
    }
};

const std::vector<string>& text_for(const string& cat) { for (auto& [k, v] : TEXT) if (k == cat) return v; return TEXT[0].second; }
const std::vector<string>* hints_for(const string& cat) { for (auto& [k, v] : SPOT_HINTS) if (k == cat) return &v; return nullptr; }

User user_by_name(Engine& e, const string& username) {
    return User::from_row(e.db.one("SELECT * FROM users WHERE username=?", {username}));
}

void create_users(Engine& e) {
    string pw = auth::hash_password(DEMO_PASSWORD);
    for (auto& s : STUDENTS)
        e.db.exec("INSERT INTO users(username,password_hash,name,role,reg_no) VALUES(?,?,?,?,?)", {s.username, pw, s.name, "student", s.extra});
    for (size_t i = 0; i < EXTRA_STUDENTS.size(); ++i) {
        char u[24]; snprintf(u, sizeof u, "s%02zu", i + 1);
        e.db.exec("INSERT INTO users(username,password_hash,name,role,reg_no) VALUES(?,?,?,?,?)",
                  {u, pw, EXTRA_STUDENTS[i], "student", "F256" + std::to_string(10100 + i)});
    }
    for (auto& s : STAFF)
        e.db.exec("INSERT INTO users(username,password_hash,name,role,office,title) VALUES(?,?,?,?,?,?)", {s.username, pw, s.name, "staff", s.extra, s.title});
    for (auto& m : MONITORS)
        e.db.exec("INSERT INTO users(username,password_hash,name,role,title) VALUES(?,?,?,?,?)", {m.username, pw, m.name, "monitor", m.title});
    ensure_accounts(e);
}

void transition(Engine& e, Ticket& t, const string& status, double at, const User& actor) {
    t.status = status; t.updated_at = at;
    if (status == "Assigned") t.assigned_to = actor.id;
    if (status == "Resolved" || status == "Closed") {
        if (!t.resolved_at) t.resolved_at = at;
        if (e.open_index.get(t.dup_key()) == t.id) e.open_index.remove(t.dup_key());
    }
    e.history(t, "status", status, "Status changed to " + status, &actor, at);
}

// Walk a ticket through its lifecycle up to `final_state`, with plausible times.
void play(Engine& e, Rng& rng, Ticket& t, const string& final_state, const User& staff, double created, double now) {
    double sla = campus::sla_hours(t.severity) * 3600.0;
    std::vector<string> steps;
    if (final_state == "Assigned") steps = {"Assigned"};
    else if (final_state == "In Progress") steps = {"Assigned", "In Progress"};
    else if (final_state == "Resolved" || final_state == "Closed") steps = {"Assigned", "In Progress", "Resolved"};
    bool done = final_state == "Resolved" || final_state == "Closed";
    double span = done ? std::min(now - created - 600, sla * rng.uniform(0.3, 1.25)) : (now - created) * 0.6;
    double at = created;
    for (size_t i = 0; i < steps.size(); ++i) {
        at = created + span * (i + 1) / steps.size() * rng.uniform(0.85, 1.0);
        transition(e, t, steps[i], at, staff);
    }
    if (final_state == "Closed") {
        double at2 = at + rng.uniform(0.1, 0.8) * std::min(20 * 3600.0, now - at);
        User rep = User::from_row(e.db.one("SELECT * FROM users WHERE id=?", {t.reporter_id}));
        t.status = "Closed"; t.closed_at = at2; t.updated_at = at2;
        t.rating = rng.weighted<int>({5, 4, 3, 2}, {45, 35, 14, 6});
        t.feedback = rng.choice<string>({"Fixed quickly, thank you!", "Good work by the team.", "Took a while but it's fixed.",
                                         "", "", "Resolved properly this time."});
        e.history(t, "closed", "Closed", "Fix confirmed by student · rated " + std::to_string(*t.rating) + "/5" +
                  (t.feedback.empty() ? "" : " · “" + t.feedback + "”"), &rep, at2);
    }
    if (t.is_open()) {                                     // escalations for tickets still open past their deadline
        double lvl_time = t.due_at;
        while (lvl_time <= now && t.level < 3) {
            t.level += 1;
            e.history(t, "escalated", t.status, "Deadline missed → escalated to level " + std::to_string(t.level) + " (" +
                      campus::level_label(t.level) + ")", nullptr, lvl_time);
            lvl_time += sla;
        }
        t.deadline = lvl_time > now ? lvl_time : now + sla;
    }
    e.save(t);
}

struct Plan { User reporter; string category, building, spot; int severity; double hours_ago; int extra; string final_state, text; bool anon; };

}  // namespace

// Accounts added after the first release: created on start-up when an older database lacks them.
void ensure_accounts(Engine& e) {
    std::lock_guard<std::recursive_mutex> g(e.mtx);
    if (!e.db.one("SELECT id FROM users WHERE username='rector'").is_null()) return;
    e.db.exec("INSERT INTO users(username,password_hash,name,role,title) VALUES(?,?,?,?,?)",
              {"rector", auth::hash_password(DEMO_PASSWORD), "Office of the Rector", "rector", "Rector · NUTECH (demo)"});
}

bool seed(Engine& e, unsigned rng_seed) {
    std::lock_guard<std::recursive_mutex> g(e.mtx);
    if (e.db.one("SELECT COUNT(*) AS n FROM users")["n"].get<long long>() > 0) return false;
    e.db.begin();
    create_users(e);
    Rng rng(rng_seed);
    double now = e.now();
    std::vector<User> students;
    for (auto& s : STUDENTS) students.push_back(user_by_name(e, s.username));
    for (size_t i = 0; i < EXTRA_STUDENTS.size(); ++i) { char u[24]; snprintf(u, sizeof u, "s%02zu", i + 1); students.push_back(user_by_name(e, u)); }
    std::vector<std::pair<string, User>> staff;
    for (auto& s : STAFF) staff.push_back({s.extra, user_by_name(e, s.username)});
    auto staff_of = [&](const string& office) -> const User& { for (auto& [o, u] : staff) if (o == office) return u; return staff[0].second; };

    std::vector<Plan> plan;
    auto locs = campus::all_locations();
    std::vector<string> cats;
    for (auto& c : campus::CATEGORIES) cats.push_back(c.key);
    const std::vector<double> weights = {9, 4, 6, 4, 7, 5, 3, 9, 6, 8, 5, 2, 3, 4};
    for (int i = 0; i < 110; ++i) {                        // background tickets over the last 21 days
        double hours_ago = rng.uniform(4, 21 * 24);
        string cat = rng.weighted(cats, weights);
        std::vector<campus::Location> fits;
        if (const auto* h = hints_for(cat))
            for (auto& l : locs) for (auto& k : *h) if (l.spot.find(k) != string::npos) { fits.push_back(l); break; }
        const campus::Location& loc = fits.empty() ? rng.choice(locs) : rng.choice(fits);
        int sev = rng.weighted<int>({1, 2, 3, 4}, {25, 42, 25, 8});
        double age_ratio = hours_ago / campus::sla_hours(sev);
        string fin;
        if (hours_ago > 72) fin = "Closed";
        else if (age_ratio > 1.6) fin = rng.weighted<string>({"Closed", "Resolved", "In Progress"}, {70, 22, 8});
        else if (age_ratio > 1) fin = rng.weighted<string>({"Closed", "Resolved", "In Progress", "Open"}, {40, 20, 25, 15});
        else fin = rng.weighted<string>({"Open", "Assigned", "In Progress", "Resolved"}, {45, 20, 25, 10});
        plan.push_back({rng.choice(students), cat, loc.building, loc.spot, sev, hours_ago,
                        rng.choice<int>({0, 0, 0, 1, 2, 3}), fin, rng.choice(text_for(cat)), rng.random() < 0.15});
    }
    for (auto& s : SHOWCASE)
        plan.push_back({user_by_name(e, s.who), s.category, s.building, s.spot, s.severity, s.hours_ago, s.extra, s.final_state, s.text, false});
    std::stable_sort(plan.begin(), plan.end(), [](const Plan& a, const Plan& b) { return a.hours_ago > b.hours_ago; });   // oldest first

    for (auto& p : plan) {
        double created = now - p.hours_ago * 3600;
        json res = e.submit(p.reporter, p.category, p.building, p.spot, p.severity, p.text, p.anon, created);
        if (res["merged"].get<bool>()) continue;
        TicketPtr t = e.tickets.get(res["id"].get<string>());
        std::vector<User> others;
        for (auto& s : students) if (s.id != p.reporter.id) others.push_back(s);
        others = rng.sample(others, p.extra);
        for (size_t i = 0; i < others.size(); ++i)
            e.me_too(others[i], t->id, "", false, created + (now - created) * (i + 1) / (p.extra + 2) * 0.7);
        play(e, rng, *t, p.final_state, staff_of(t->office), created, now);
    }

    // a few notifications so inboxes are not empty
    e.db.exec("DELETE FROM notifications");
    e.notifications = dsa::Queue<json>();
    User ali = user_by_name(e, "ali");
    e.tickets.for_each([&](const string&, const TicketPtr& t) {
        if (t->reporter_id == ali.id && t->status == "Resolved")
            e.notify("user", std::to_string(ali.id), t->id, t->id + " was marked resolved. Please confirm the fix or reopen it.", "success");
    });
    e.notify("role", "monitor", "", "Welcome back. Escalated tickets are listed on your dashboard.", "info");
    e.dispatch();
    e.db.commit();
    e.load();
    return true;
}
