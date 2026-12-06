// Campus configuration: buildings, team bases, walkways, offices and categories.
//
// The map follows the real NUTECH University site on IJP Road, Islamabad.
// The boundary, internal roads and sports pitches come from OpenStreetMap
// (© OpenStreetMap contributors, ODbL); building footprints were traced by
// hand from satellite imagery. Building names are indicative.
//
// Positions are stored in metres in a frame aligned with the campus: u runs
// along the campus from the IJP Road edge (u = 0) to the north-west end, and
// w runs across it from the western road (w = 0) to the eastern tree belt.
// The browser map is that frame rotated so the campus lies horizontally
// (1.3 px per metre), and walking distances (edge weights) come from the same
// coordinates, so the picture and the graph always agree.
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "nlohmann/json.hpp"

namespace campus {

using json = nlohmann::ordered_json;

struct BuildingDef { std::string id, name; double u, w; bool critical; std::vector<std::string> spots; double foot_u, foot_w; };
struct TeamDef { std::string id, name; double u, w; std::string office; };
struct LatLon { double lat, lon; };
struct NamedLine { std::string name; std::vector<LatLon> pts; };
struct Category { std::string key, label, office, icon, hint; };
struct Tag { std::string key, label, color, icon; };
struct Place { std::string id, tag, hours, desc; std::vector<std::string> amenities; };

// raw tables (campus_data.cpp)
extern const std::vector<BuildingDef> BUILDINGS_DEF;
extern const std::vector<TeamDef> TEAMS_DEF;
extern const std::vector<std::pair<std::string, std::string>> WALKWAYS;
extern const std::vector<LatLon> OSM_BOUNDARY;
extern const std::vector<NamedLine> OSM_ROADS, OSM_OUTER, OSM_PITCHES;
extern const std::vector<std::string> OFFICES;
constexpr int MAX_LEVEL = 4;   // 1 office, 2 head of office, 3 faculty monitor, 4 Rector
extern const std::vector<Category> CATEGORIES;
extern const std::vector<Tag> TAGS;
extern const std::vector<Place> PLACES;

constexpr double MAP_W = 1040, MAP_H = 520, SCALE = 1.3;     // SVG size, px per metre

// A building or team base placed on the map (x, y in SVG pixels).
struct Node { std::string id, name; double x, y; bool critical = false; std::vector<std::string> spots; std::string office; };

const std::vector<Node>& buildings();            // in table order
const std::vector<Node>& teams();
const Node* building(const std::string& id);     // nullptr if unknown
const Node* team(const std::string& id);
const Category* category(const std::string& key);
const Place* place(const std::string& id);
bool is_office(const std::string& o);
bool has_spot(const std::string& building_id, const std::string& spot);

std::string node_name(const std::string& id);
int walk_distance(const std::string& u, const std::string& v);   // metres, rounded to 5
std::string location_label(const std::string& building_id, const std::string& spot);
struct Location { std::string building, spot, label; };
std::vector<Location> all_locations();

std::pair<double, double> uw_xy(double u, double w);
std::pair<double, double> latlon_xy(double lat, double lon);
json geometry();                                  // everything the browser needs to draw the base map

// severity, SLA and escalation levels
std::string severity_label(int s);                // 1 Low .. 4 Critical
int sla_hours(int s);                             // 4: 4 h, 3: 24 h, 2: 72 h, 1: 168 h
std::string level_label(int l);
bool is_open_state(const std::string& status);

}  // namespace campus
