// CampusPulse core engine.
//
// SQLite is the permanent store (source of truth). On start-up every ticket is
// loaded into the hand-written in-memory structures below, so the system
// recovers fully after a restart:
//
//   tickets          HashMap      ticket id -> Ticket                    O(1)
//   open_index       HashMap      building|spot|category -> id          duplicate merge
//   category_office  HashMap      category -> office                     routing
//   office_heaps     HashMap      office -> MaxHeap (priority queue)    urgency
//   deadline_heap    MinHeap      (deadline, id), lazy deletion         SLA / escalation
//   graph            Graph        campus walkways + Dijkstra            nearest team, directions
//   trie             Trie         every room / spot on campus           autocomplete
//   keywords         HashMap      word -> set of ticket ids             keyword search
//   timelines        HashMap      id -> DoublyLinkedList of events      status history
//   undo_stacks      HashMap      staff id -> Stack                     undo
//   notifications    Queue        FIFO alert delivery
//   by_created       vector       merge-sorted by time; binary search   date ranges, trends
#pragma once
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "campus.hpp"
#include "db.hpp"
#include "dsa/graph.hpp"
#include "dsa/hashmap.hpp"
#include "dsa/heap.hpp"
#include "dsa/linear.hpp"
#include "dsa/sorting.hpp"
#include "dsa/trie.hpp"
#include "dsa/trace.hpp"

struct EngineError : std::runtime_error { using std::runtime_error::runtime_error; };

struct User {
    long long id = 0;
    std::string username, name, role, office, reg_no, title;
    static User from_row(const json& r);
    json to_json() const;
};

struct Ticket {
    std::string id; int num = 0;
    std::string category, building, spot; int severity = 2;
    std::string description, status, office, team; int team_distance = 0; std::string route = "[]";
    int level = 1;
    double created_at = 0, due_at = 0, deadline = 0, updated_at = 0;
    std::optional<double> resolved_at, closed_at;
    long long reporter_id = 0; bool anonymous = false; int report_count = 1;
    std::optional<long long> assigned_to; std::optional<int> rating; std::string feedback;
    double priority = 0;            // in memory only

    bool is_open() const { return campus::is_open_state(status); }
    std::string location() const { return campus::location_label(building, spot); }
    std::string dup_key() const { return building + "|" + spot + "|" + category; }
    static std::shared_ptr<Ticket> from_row(const json& r);
    json to_row() const;           // every column, for INSERT / UPDATE
};
using TicketPtr = std::shared_ptr<Ticket>;

struct SearchQuery {
    std::string q, status, category, office, building, sort = "priority";
    std::optional<double> date_from, date_to;
    bool desc = true;
    std::optional<long long> mine_user;
    size_t limit = 500;
};

class Engine {
public:
    std::recursive_mutex mtx;            // one engine, many request threads
    Db db;

    // static structures
    dsa::Graph graph;
    dsa::HashMap<std::string, std::string> category_office;
    dsa::HashMap<std::string, std::vector<std::string>> office_teams;
    dsa::Trie trie;
    dsa::HashMap<std::string, std::pair<std::string, std::string>> location_lookup;   // label -> (building, spot)

    // live structures
    dsa::HashMap<std::string, TicketPtr> tickets{64};
    dsa::HashMap<std::string, std::string> open_index{64};
    dsa::HashMap<std::string, dsa::HashMap<std::string, bool>> keywords{256};
    dsa::HashMap<std::string, dsa::DoublyLinkedList<json>> timelines{64};
    dsa::HashMap<long long, dsa::Stack<json>> undo_stacks;
    dsa::Queue<json> notifications;
    dsa::MinHeap<double, std::string> deadline_heap;
    dsa::HashMap<std::string, dsa::MaxHeap> office_heaps;
    dsa::HashMap<std::string, dsa::HashMap<long long, bool>> reporters{64};
    std::vector<TicketPtr> by_created;
    double offset = 0, last_rebuild = 0;
    int next_num = 1001;

    explicit Engine(const std::string& db_path);

    double now() const;
    void load();
    double compute_priority(const Ticket& t, double now) const;
    static std::vector<std::string> words(const std::string& text);

    TicketPtr get(const std::string& id) const;
    dsa::Graph::Nearest route(const std::string& building, const std::string& office, bool record = false) const;

    json check_duplicate(const std::string& building, const std::string& spot, const std::string& category) const;
    json submit(const User& u, const std::string& category, const std::string& building, const std::string& spot,
                int severity, std::string description, bool anonymous = false, std::optional<double> at = {});
    json me_too(const User& u, const std::string& id, const std::string& note = "", bool anonymous = false,
                std::optional<double> at = {});

    std::vector<TicketPtr> queue_for(const std::string& office) const;
    std::string take_next(const User& staff);
    TicketPtr update_status(const User& staff, const std::string& id, const std::string& status, const std::string& note = "");
    TicketPtr undo(const User& staff);
    std::vector<json> undo_depth(long long staff_id) const;

    TicketPtr confirm(const User& u, const std::string& id, int rating, const std::string& feedback);
    TicketPtr reopen(const User& u, const std::string& id, const std::string& reason);
    TicketPtr escalate(const User& monitor, const std::string& id, const std::string& note);
    TicketPtr reassign(const User& monitor, const std::string& id, const std::string& office);

    // leadership oversight: department workload, reminders and the Rector's view
    struct OfficeLoad { int open = 0, overdue = 0, due_soon = 0, top_level = 1, at_rector = 0, waiting_confirm = 0; double oldest_overdue = 0; };
    OfficeLoad office_load(const std::string& office, double now);
    int send_reminders();
    json remind(const User& from, const std::string& office, const std::string& note);
    json oversight();

    // 24-hour alarm: an issue still unresolved a day after it was reported sounds an alarm at its office,
    // again every further day, until it is resolved. Staff can acknowledge it to silence the sound for an hour.
    static constexpr double ALARM_HOURS = 24, ALARM_SNOOZE_H = 1;
    int alarm_check();
    json alarms(const std::string& office);          // "" = every office
    int ack_alarms(const User& staff);

    std::vector<std::string> sla_check();
    bool refresh_priorities(bool force = false);
    int dispatch();
    void tick();
    json time_warp(double hours);

    std::vector<TicketPtr> search(const SearchQuery& sq);
    json dashboard();
    json activity(int limit = 12, const std::string& office = "");
    json summary(const Ticket& t, const User* viewer = nullptr);
    json detail(const std::string& id, const User& viewer);

    // used by the seeder
    json history(Ticket& t, const std::string& kind, const std::string& status, const std::string& note,
                 const User* actor, std::optional<double> at = {});
    void save(const Ticket& t);
    void notify(const std::string& kind, const std::string& to, const std::string& ticket_id, const std::string& msg,
                const std::string& level = "info");
    std::string setting(const std::string& key, const std::string& dflt = "");
    void set_setting(const std::string& key, const std::string& value);

private:
    void build_static();
    void index_keywords(const Ticket& t);
    void heap_add(Ticket& t);
    std::vector<std::pair<std::string, bool>> reporter_names(const Ticket& t);
};

double round_to(double x, int digits);
