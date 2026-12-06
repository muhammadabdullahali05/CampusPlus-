#include "campus.hpp"

#include <cmath>

namespace campus {

namespace {
// geo frame anchored on two OpenStreetMap corners of the campus
constexpr double LAT0 = 33.6280, LON0 = 73.0110, PI = 3.14159265358979323846;
const double KX = std::cos(LAT0 * PI / 180) * 111320, KY = 110540;
constexpr double X0 = 30, Y0 = 60, U1 = 700, W1 = 306;

std::pair<double, double> metres(double lat, double lon) { return {(lon - LON0) * KX, (lat - LAT0) * KY}; }

struct Frame {
    double swx, swy, eux, euy, ewx, ewy;
    Frame() {
        auto sw = metres(33.62504, 73.01148), nw = metres(33.63022, 73.00757);
        double L = std::hypot(nw.first - sw.first, nw.second - sw.second);
        swx = sw.first; swy = sw.second;
        eux = (nw.first - sw.first) / L; euy = (nw.second - sw.second) / L;    // along the campus (towards NW)
        ewx = euy; ewy = -eux;                                                 // across it (towards NE)
    }
};
const Frame& frame() { static Frame f; return f; }

double r1(double x) { return std::round(x * 10) / 10; }

json pts(const std::vector<LatLon>& v) {
    json a = json::array();
    for (auto& p : v) { auto xy = latlon_xy(p.lat, p.lon); a.push_back({xy.first, xy.second}); }
    return a;
}
}  // namespace

std::pair<double, double> uw_xy(double u, double w) { return {r1(X0 + (U1 - u) * SCALE), r1(Y0 + (W1 - w) * SCALE)}; }

std::pair<double, double> latlon_xy(double lat, double lon) {
    const Frame& f = frame();
    auto m = metres(lat, lon);
    double dx = m.first - f.swx, dy = m.second - f.swy;
    return uw_xy(dx * f.eux + dy * f.euy, dx * f.ewx + dy * f.ewy);
}

const std::vector<Node>& buildings() {
    static std::vector<Node> v = [] {
        std::vector<Node> out;
        for (auto& b : BUILDINGS_DEF) { auto xy = uw_xy(b.u, b.w); out.push_back({b.id, b.name, xy.first, xy.second, b.critical, b.spots, ""}); }
        return out;
    }();
    return v;
}
const std::vector<Node>& teams() {
    static std::vector<Node> v = [] {
        std::vector<Node> out;
        for (auto& t : TEAMS_DEF) { auto xy = uw_xy(t.u, t.w); out.push_back({t.id, t.name, xy.first, xy.second, false, {}, t.office}); }
        return out;
    }();
    return v;
}
const Node* building(const std::string& id) { for (auto& b : buildings()) if (b.id == id) return &b; return nullptr; }
const Node* team(const std::string& id) { for (auto& t : teams()) if (t.id == id) return &t; return nullptr; }
const Category* category(const std::string& key) { for (auto& c : CATEGORIES) if (c.key == key) return &c; return nullptr; }
const Place* place(const std::string& id) { for (auto& p : PLACES) if (p.id == id) return &p; return nullptr; }
bool is_office(const std::string& o) { for (auto& x : OFFICES) if (x == o) return true; return false; }
bool has_spot(const std::string& bid, const std::string& spot) {
    const Node* b = building(bid);
    if (!b) return false;
    for (auto& s : b->spots) if (s == spot) return true;
    return false;
}

std::string node_name(const std::string& id) {
    if (const Node* b = building(id)) return b->name;
    if (const Node* t = team(id)) return t->name;
    return id;
}
static const Node* any_node(const std::string& id) { const Node* n = building(id); return n ? n : team(id); }

int walk_distance(const std::string& u, const std::string& v) {
    const Node *a = any_node(u), *b = any_node(v);
    double m = std::hypot(b->x - a->x, b->y - a->y) / SCALE * 1.15;      // +15% for real paths
    return (int)(std::round(m / 5.0) * 5);
}
std::string location_label(const std::string& bid, const std::string& spot) {
    const Node* b = building(bid);
    return (b ? b->name : bid) + " · " + spot;
}
std::vector<Location> all_locations() {
    std::vector<Location> out;
    for (auto& b : buildings()) for (auto& s : b.spots) out.push_back({b.id, s, b.name + " · " + s});
    return out;
}

json geometry() {
    auto n0 = latlon_xy(33.6280, 73.0110), n1 = latlon_xy(33.6285, 73.0110);
    double nx = n1.first - n0.first, ny = n1.second - n0.second, ln = std::hypot(nx, ny);
    json g;
    g["w"] = MAP_W; g["h"] = MAP_H; g["scale"] = SCALE;
    g["boundary"] = pts(OSM_BOUNDARY);
    g["roads"] = json::array();
    for (auto& r : OSM_ROADS) g["roads"].push_back({{"id", r.name}, {"pts", pts(r.pts)}});
    g["outer"] = json::array();
    for (auto& r : OSM_OUTER) g["outer"].push_back({{"name", r.name}, {"pts", pts(r.pts)}});
    g["pitches"] = json::array();
    for (auto& r : OSM_PITCHES) g["pitches"].push_back({{"name", r.name}, {"pts", pts(r.pts)}});
    auto c = uw_xy(150, 194);
    g["garden"] = {{"c", {c.first, c.second}}, {"r", 32 * SCALE}};
    g["open_ground"] = json::array();
    for (auto [u, w] : std::vector<std::pair<double, double>>{{275, 232}, {322, 232}, {330, 270}, {282, 286}}) {
        auto p = uw_xy(u, w); g["open_ground"].push_back({p.first, p.second});
    }
    g["north"] = {std::round(nx / ln * 1e4) / 1e4, std::round(ny / ln * 1e4) / 1e4};
    g["houses"] = json::array();
    for (int u = 574; u < 660; u += 14)
        for (int w = 62; w < 118; w += 13)
            if (!(604 <= u && u <= 626 && 75 <= w && w <= 101)) { auto p = uw_xy(u, w); g["houses"].push_back({p.first, p.second}); }
    g["footprints"] = json::object();
    for (auto& b : BUILDINGS_DEF) g["footprints"][b.id] = {r1(b.foot_u * SCALE), r1(b.foot_w * SCALE)};
    g["credit"] = "Base map © OpenStreetMap contributors";
    return g;
}

std::string severity_label(int s) {
    switch (s) { case 1: return "Low"; case 2: return "Medium"; case 3: return "High"; case 4: return "Critical"; }
    return "?";
}
int sla_hours(int s) {
    switch (s) { case 4: return 4; case 3: return 24; case 2: return 72; default: return 168; }
}
std::string level_label(int l) {
    switch (l) { case 1: return "Responsible office"; case 2: return "Head of office"; case 3: return "Faculty monitor"; default: return "Rector"; }
}
bool is_open_state(const std::string& s) { return s == "Open" || s == "Assigned" || s == "In Progress" || s == "Reopened"; }

}  // namespace campus
