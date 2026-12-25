// Integration tests: report -> merge -> route -> escalate -> resolve -> confirm / reopen,
// SLA escalation with the time machine, restart recovery, search and dashboard.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>

#include "campus.hpp"
#include "engine.hpp"
#include "seed.hpp"

namespace fs = std::filesystem;
using std::string;

class EngineTest : public ::testing::Test {
protected:
    string path;
    std::unique_ptr<Engine> eng;
    void SetUp() override {
        path = (fs::temp_directory_path() / ("cp_test_" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) + "_" +
                                             ::testing::UnitTest::GetInstance()->current_test_info()->name() + ".db")).string();
        cleanup();
        eng = std::make_unique<Engine>(path);
        seed(*eng);
    }
    void TearDown() override { eng.reset(); cleanup(); }
    void cleanup() { for (auto s : {"", "-wal", "-shm"}) fs::remove(path + s); }
    User user(const string& name) { return User::from_row(eng->db.one("SELECT * FROM users WHERE username=?", {name})); }
};

TEST_F(EngineTest, SeedIsConsistent) {
    EXPECT_GT(eng->tickets.size(), 50u);
    for (auto& o : campus::OFFICES) EXPECT_TRUE(eng->office_heaps.find(o)->is_valid()) << o;
    eng->tickets.for_each([&](const string&, const TicketPtr& t) {
        if (t->is_open()) { EXPECT_EQ(eng->open_index.get(t->dup_key()), t->id); }
    });
}

TEST_F(EngineTest, FullLifecycle) {
    User ali = user("ali"), fah = user("faheem"), staff = user("electrical");
    json r = eng->submit(ali, "lights", "mosque", "Prayer Hall", 2, "Two tube lights are not working in the prayer hall.");
    EXPECT_FALSE(r["merged"].get<bool>());
    EXPECT_EQ(r["office"], "Electrical");
    string tid = r["id"];
    auto* heap = eng->office_heaps.find("Electrical");
    double p1 = heap->priority_of(tid);
    json m = eng->submit(fah, "lights", "mosque", "Prayer Hall", 2, "Same problem here, lights are off.");
    EXPECT_TRUE(m["merged"].get<bool>());
    EXPECT_EQ(m["id"], tid);
    EXPECT_EQ(m["reports"], 2);
    EXPECT_GT(heap->priority_of(tid), p1);                                   // update-key raised it
    EXPECT_TRUE(eng->me_too(fah, tid)["already"].get<bool>());               // no double counting

    eng->update_status(staff, tid, "In Progress");
    eng->update_status(staff, tid, "Resolved");
    EXPECT_FALSE(heap->contains(tid));
    EXPECT_TRUE(eng->check_duplicate("mosque", "Prayer Hall", "lights").is_null());
    eng->undo(staff);                                                         // stack pop: back to In Progress
    EXPECT_EQ(eng->get(tid)->status, "In Progress");
    EXPECT_TRUE(heap->contains(tid));
    eng->update_status(staff, tid, "Resolved");
    EXPECT_THROW(eng->confirm(user("student"), tid, 5, ""), EngineError);   // not a reporter
    eng->reopen(fah, tid, "still dark");
    EXPECT_EQ(eng->get(tid)->status, "Reopened");
    eng->update_status(staff, tid, "Resolved");
    eng->confirm(ali, tid, 5, "Great");
    EXPECT_EQ(eng->get(tid)->status, "Closed");
    EXPECT_EQ(eng->get(tid)->rating.value_or(0), 5);
    auto tl = eng->timelines.find(tid)->to_vector();
    ASSERT_GE(tl.size(), 4u);
    EXPECT_EQ(tl[0]["kind"], "created");
    EXPECT_EQ(tl[1]["kind"], "routed");
    EXPECT_EQ(tl[2]["kind"], "merged");
    EXPECT_EQ(tl.back()["kind"], "closed");
}

TEST_F(EngineTest, WrongOfficeAndBadTransition) {
    string tid = eng->submit(user("ali"), "wifi", "mosque", "Ablution Area", 1, "Wi-Fi not reachable at all here.")["id"];
    EXPECT_THROW(eng->update_status(user("maintenance"), tid, "Resolved"), EngineError);
    EXPECT_THROW(eng->update_status(user("it"), tid, "Closed"), EngineError);
}

TEST_F(EngineTest, SlaEscalationWithTimeWarp) {
    string tid = eng->submit(user("ali"), "power", "mosque", "Prayer Hall", 4, "No power at all, sockets sparking.")["id"];
    EXPECT_EQ(eng->get(tid)->level, 1);
    eng->time_warp(4.1);
    EXPECT_EQ(eng->get(tid)->level, 2);
    eng->time_warp(4.1);
    EXPECT_EQ(eng->get(tid)->level, 3);
    bool level3 = false;
    for (auto& r : eng->db.query("SELECT message FROM notifications WHERE ticket_id=?", {tid}))
        level3 |= r["message"].get<string>().find("level 3") != string::npos;
    EXPECT_TRUE(level3);
}

TEST_F(EngineTest, FourthMissedDeadlineReachesRector) {
    string tid = eng->submit(user("ali"), "power", "mosque", "Prayer Hall", 4, "No power at all, sockets sparking.")["id"];
    for (int i = 0; i < 3; ++i) eng->time_warp(4.1);
    EXPECT_EQ(eng->get(tid)->level, 4);
    eng->time_warp(4.1);
    EXPECT_EQ(eng->get(tid)->level, 4);  // the Rector is the top
    json r = eng->db.one("SELECT COUNT(*) AS c FROM notifications WHERE recipient_kind='role' AND recipient='rector' AND ticket_id=?", {tid});
    EXPECT_GE(r["c"].get<long long>(), 1);
    EXPECT_THROW(eng->escalate(user("rector"), tid, ""), EngineError);
}

TEST_F(EngineTest, RemindersAndOversight) {
    eng->time_warp(13);  // past every reminder interval
    json n = eng->db.one("SELECT COUNT(*) AS c FROM notifications WHERE recipient_kind='office' AND message LIKE 'Reminder:%'");
    EXPECT_GT(n["c"].get<long long>(), 0);
    json o = eng->oversight();
    EXPECT_EQ(o["offices"].size(), campus::OFFICES.size());
    EXPECT_LE(o["delays"].size(), 15u);
    int open = 0;
    for (auto& x : o["offices"]) open += x["open"].get<int>();
    EXPECT_EQ(open, o["kpi"]["open"].get<int>());
    string office = campus::OFFICES.front();
    EXPECT_NO_THROW(eng->remind(user("rector"), office, "Please clear these today."));
    EXPECT_THROW(eng->remind(user("rector"), office, ""), EngineError);  // rate limited
    EXPECT_THROW(eng->remind(user("rector"), "Nowhere", ""), EngineError);
}

TEST_F(EngineTest, OldDatabaseGetsRectorRole) {
    eng.reset();
    {
        Db d(path);
        d.exec_script("PRAGMA foreign_keys=OFF; DELETE FROM users WHERE role='rector';"
                      "CREATE TABLE u2 AS SELECT * FROM users; DROP TABLE users;"
                      "CREATE TABLE users(id INTEGER PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL, name TEXT NOT NULL,"
                      " role TEXT NOT NULL CHECK(role IN ('student','staff','monitor')), office TEXT, reg_no TEXT, title TEXT);"
                      "INSERT INTO users SELECT * FROM u2; DROP TABLE u2;");
    }
    eng = std::make_unique<Engine>(path);
    ensure_accounts(*eng);
    EXPECT_EQ(user("rector").role, "rector");
    EXPECT_EQ(user("ali").role, "student");
}

TEST_F(EngineTest, AlarmAfter24HoursUntilResolved) {
    string tid = eng->submit(user("ali"), "furniture", "library", "Reading Hall", 1, "Three chairs are broken in the reading hall.")["id"];
    eng->tick();
    auto has = [&](const json& list) { for (auto& a : list) if (a["id"] == tid) return true; return false; };
    EXPECT_FALSE(has(eng->alarms("Maintenance")));
    eng->time_warp(25);
    json list = eng->alarms("Maintenance");
    ASSERT_TRUE(has(list));
    json n = eng->db.one("SELECT COUNT(*) AS c FROM notifications WHERE ticket_id=? AND message LIKE 'ALARM:%'", {tid});
    EXPECT_EQ(n["c"].get<long long>(), 1);
    eng->time_warp(1);                                  // no second alarm on the same day
    n = eng->db.one("SELECT COUNT(*) AS c FROM notifications WHERE ticket_id=? AND message LIKE 'ALARM:%'", {tid});
    EXPECT_EQ(n["c"].get<long long>(), 1);
    EXPECT_GT(eng->ack_alarms(user("maintenance")), 0);
    for (auto& a : eng->alarms("Maintenance")) if (a["id"] == tid) EXPECT_TRUE(a["acked"].get<bool>());
    eng->update_status(user("maintenance"), tid, "Assigned", "");
    eng->update_status(user("maintenance"), tid, "In Progress", "");
    eng->update_status(user("maintenance"), tid, "Resolved", "Chairs replaced.");
    EXPECT_FALSE(has(eng->alarms("Maintenance")));
}

TEST_F(EngineTest, DsaTraceRecordsTheStructuresUsed) {
    std::vector<string> used;
    {
        dsa::TraceScope scope;
        eng->submit(user("ali"), "power", "library", "Digital Section", 3, "Sockets in the digital section have no power.");
        for (auto& o : scope.ops) used.push_back(o.ds);
    }
    for (string ds : {"HashMap", "Dijkstra", "MaxHeap", "MinHeap", "Queue", "Doubly linked list"})
        EXPECT_NE(std::find(used.begin(), used.end(), ds), used.end()) << ds;
    dsa::trace("HashMap", "outside", "O(1)");             // no scope: nothing is recorded, nothing breaks
    EXPECT_FALSE(dsa::tracing());
}

TEST_F(EngineTest, RestartRebuildsStructures) {
    string tid = eng->submit(user("ali"), "furniture", "mosque", "Prayer Hall", 2, "Broken rack for shoes near the door.")["id"];
    Engine e2(path);
    EXPECT_NE(e2.get(tid), nullptr);
    EXPECT_TRUE(e2.office_heaps.find("Maintenance")->contains(tid));
    EXPECT_EQ(e2.check_duplicate("mosque", "Prayer Hall", "furniture")["id"], tid);
}

TEST_F(EngineTest, SearchAndDashboard) {
    SearchQuery q; q.q = "wifi";
    auto res = eng->search(q);
    ASSERT_FALSE(res.empty());
    for (auto& t : res) {
        string d = t->description; for (auto& c : d) c = (char)std::tolower((unsigned char)c);
        EXPECT_TRUE(t->category == "wifi" || d.find("wifi") != string::npos || d.find("wi-fi") != string::npos) << t->id;
    }
    json d = eng->dashboard();
    EXPECT_EQ(d["kpi"]["total"].get<size_t>(), eng->tickets.size());
    EXPECT_EQ(d["trend"].size(), 14u);
    EXPECT_EQ(d["hotspots"].size(), 5u);
}

TEST_F(EngineTest, CampusGraphIsConnected) {
    for (auto& a : campus::buildings()) {
        auto r = eng->graph.dijkstra(a.id);
        for (auto& b : campus::buildings()) EXPECT_TRUE(r.dist.contains(b.id)) << a.id << " -> " << b.id;
    }
    auto r = eng->graph.dijkstra("main_gate");
    auto path = dsa::Graph::path_to(r.prev, "library");
    ASSERT_GE(path.size(), 2u);
    EXPECT_EQ(path.front(), "main_gate");
    EXPECT_EQ(path.back(), "library");
}
