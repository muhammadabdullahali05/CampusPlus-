// Campus data tables (positions in metres in the campus-aligned frame; see campus.hpp).
// Generated once from OpenStreetMap geometry and satellite tracing; edit freely.
#include "campus.hpp"

namespace campus {

const std::vector<BuildingDef> BUILDINGS_DEF = {
    {"main_gate", "Main Gate", 4, 150, false, {"Gate Area", "Visitor Lounge"}, 12, 26},
    {"parking", "Parking", 30, 96, false, {"Car Park", "Bike Stand"}, 34, 28},
    {"acad_a", "Academic Block A", 76, 41, false, {"Room 101", "Room 204", "Lecture Theatre 1", "Corridor (1st Floor)", "Washrooms"}, 58, 40},
    {"admin", "Admin Block", 104, 100, false, {"Reception", "Accounts Office", "Corridor", "Washrooms"}, 44, 34},
    {"acad_b", "Academic Block B", 65, 201, false, {"Class Room 12", "Class Room 18", "Corridor", "Washrooms"}, 60, 22},
    {"exam", "Examination Hall", 65, 257, true, {"Hall 1", "Hall 2"}, 50, 24},
    {"medical", "Medical Centre", 169, 27, true, {"Clinic", "Waiting Area"}, 26, 18},
    {"auditorium", "Auditorium", 168, 261, false, {"Main Hall", "Stage", "Green Room"}, 36, 30},
    {"cafeteria", "Cafeteria", 226, 52, false, {"Dining Hall", "Kitchen", "Washrooms"}, 34, 24},
    {"library", "Library", 240, 133, false, {"Reading Hall", "Ground Floor", "Digital Section", "Washrooms"}, 40, 26},
    {"labs", "Engineering Labs", 235, 218, true, {"Lab 1", "Lab 3", "Computer Lab 2", "Electronics Lab"}, 74, 26},
    {"hostel_a", "Hostel A", 304, 45, false, {"Room 110", "Common Room", "Washrooms", "Mess"}, 56, 18},
    {"mosque", "Mosque", 316, 118, false, {"Prayer Hall", "Ablution Area"}, 24, 22},
    {"hostel_b", "Hostel B", 384, 181, false, {"Room 214", "Common Room", "Washrooms", "Mess"}, 64, 22},
    {"sports", "Sports Complex", 440, 190, false, {"Gym", "Cricket Ground", "Changing Rooms"}, 34, 22},
    {"residences", "Faculty Residences", 615, 88, false, {"Street 1", "Street 3", "Community Park"}, 96, 70},
};

const std::vector<TeamDef> TEAMS_DEF = {
    {"tb_sec", "Security Office", 14, 182, "Security"},
    {"tb_sec_e", "Security Post North Gate", 676, 40, "Security"},
    {"tb_maint_s", "Maintenance Store", 128, 16, "Maintenance"},
    {"tb_maint_n", "Maintenance Workshop", 340, 236, "Maintenance"},
    {"tb_elec_n", "Electrical Sub-station", 282, 288, "Electrical"},
    {"tb_elec_w", "Electrical Workshop", 520, 52, "Electrical"},
    {"tb_it", "IT Help Desk", 112, 150, "IT Services"},
    {"tb_it_lab", "IT Lab Support", 200, 190, "IT Services"},
    {"tb_house", "Housekeeping Store", 196, 92, "Housekeeping"},
    {"tb_house_e", "Housekeeping Unit East", 116, 290, "Housekeeping"},
    {"tb_warden", "Hostel Warden Office", 350, 74, "Hostel Administration"},
};

const std::vector<std::pair<std::string, std::string>> WALKWAYS = {
    {"main_gate", "tb_sec"}, {"main_gate", "parking"}, {"main_gate", "acad_b"}, {"main_gate", "tb_it"},
    {"parking", "acad_a"}, {"parking", "admin"}, {"tb_sec", "acad_b"}, {"tb_sec", "exam"},
    {"acad_a", "admin"}, {"acad_a", "tb_maint_s"}, {"acad_a", "medical"}, {"tb_maint_s", "medical"},
    {"admin", "tb_it"}, {"admin", "medical"}, {"admin", "tb_house"}, {"tb_it", "acad_b"},
    {"acad_b", "exam"}, {"exam", "tb_house_e"}, {"tb_house_e", "auditorium"}, {"acad_b", "tb_it_lab"},
    {"tb_it", "tb_it_lab"}, {"tb_it_lab", "auditorium"}, {"tb_it_lab", "labs"}, {"tb_it_lab", "library"},
    {"auditorium", "labs"}, {"medical", "tb_house"}, {"medical", "cafeteria"}, {"tb_house", "cafeteria"},
    {"tb_house", "library"}, {"cafeteria", "hostel_a"}, {"cafeteria", "library"}, {"library", "mosque"},
    {"library", "labs"}, {"labs", "tb_elec_n"}, {"labs", "tb_maint_n"}, {"tb_elec_n", "tb_maint_n"},
    {"hostel_a", "tb_warden"}, {"hostel_a", "mosque"}, {"mosque", "tb_warden"}, {"mosque", "hostel_b"},
    {"tb_maint_n", "hostel_b"}, {"hostel_b", "sports"}, {"tb_warden", "tb_elec_w"}, {"sports", "tb_elec_w"},
    {"tb_elec_w", "residences"}, {"sports", "residences"}, {"residences", "tb_sec_e"},
};

const std::vector<LatLon> OSM_BOUNDARY = {{33.62504, 73.01148}, {33.62661, 73.0142}, {33.63181, 73.01009}, {33.63022, 73.00757}};

const std::vector<NamedLine> OSM_ROADS = {
    {"svc_main", {{33.63023, 73.00747}, {33.63007, 73.00761}, {33.6298, 73.00783}, {33.6289, 73.00856}, {33.62768, 73.00954}, {33.62707, 73.01003}, {33.62666, 73.01029}, {33.62658, 73.01058}, {33.62662, 73.0108}, {33.62669, 73.01093}, {33.62713, 73.01157}, {33.62719, 73.0117}, {33.62711, 73.01178}}},
    {"svc_a", {{33.62711, 73.01178}, {33.62705, 73.01165}, {33.62668, 73.01098}, {33.62665, 73.01085}}},
    {"svc_b", {{33.6257, 73.01294}, {33.62609, 73.01257}, {33.62705, 73.01165}, {33.62713, 73.01157}}},
    {"svc_c", {{33.6289, 73.00856}, {33.6299, 73.01021}, {33.62995, 73.01021}}},
    {"svc_d", {{33.63112, 73.00928}, {33.63155, 73.01005}}},
    {"svc_e", {{33.62995, 73.01021}, {33.63083, 73.00947}, {33.63105, 73.00929}, {33.63112, 73.00928}}},
    {"svc_f", {{33.6298, 73.00783}, {33.63033, 73.0087}, {33.63083, 73.00947}}},
    {"svc_g", {{33.63007, 73.00761}, {33.63041, 73.00823}, {33.63057, 73.00852}}},
    {"svc_h", {{33.63078, 73.00831}, {33.63031, 73.00749}, {33.63023, 73.00747}}},
    {"svc_i", {{33.63033, 73.0087}, {33.63057, 73.00852}, {33.63076, 73.00836}, {33.63078, 73.00831}}},
    {"svc_j", {{33.62768, 73.00954}, {33.62833, 73.01058}, {33.62893, 73.01155}}},
    {"svc_k", {{33.62609, 73.01257}, {33.62603, 73.01248}, {33.62588, 73.0123}, {33.62575, 73.01208}, {33.62565, 73.01198}, {33.6255, 73.01183}, {33.62531, 73.0115}, {33.6253, 73.01141}, {33.62583, 73.01097}}},
};

const std::vector<NamedLine> OSM_OUTER = {
    {"IJP Road", {{33.62346, 73.00961}, {33.62389, 73.01044}, {33.62468, 73.01192}, {33.62486, 73.01228}, {33.62524, 73.01303}, {33.62621, 73.01487}}},
    {"Service Road", {{33.62481, 73.0114}, {33.62513, 73.01198}, {33.62532, 73.01225}, {33.62562, 73.01277}, {33.62574, 73.01302}, {33.6265, 73.01453}}},
    {"West Road", {{33.62481, 73.0114}, {33.62532, 73.01108}, {33.62588, 73.01064}, {33.62663, 73.01006}, {33.62689, 73.0099}, {33.62713, 73.00943}, {33.62882, 73.00604}}},
};

const std::vector<NamedLine> OSM_PITCHES = {
    {"Cricket Ground", {{33.63095, 73.00947}, {33.63042, 73.00992}, {33.6309, 73.01075}, {33.63141, 73.01029}, {33.63147, 73.01012}, {33.63107, 73.00937}}},
    {"Practice Ground", {{33.62955, 73.01013}, {33.62907, 73.01051}, {33.62858, 73.00976}, {33.62907, 73.00932}}},
    {"Tennis", {{33.62958, 73.01026}, {33.62964, 73.01036}, {33.62942, 73.01054}, {33.62935, 73.01044}}},
    {"Hockey", {{33.62929, 73.01042}, {33.62954, 73.01084}, {33.62935, 73.011}, {33.6291, 73.01057}}},
};

const std::vector<std::string> OFFICES = {"Maintenance", "Electrical", "IT Services", "Housekeeping", "Security", "Hostel Administration"};

const std::vector<Category> CATEGORIES = {
    {"lights", "Lights & Bulbs", "Electrical", "lightbulb", "Fused bulb, flickering tube light"},
    {"power", "Power Outage", "Electrical", "zap", "No electricity, tripped breaker"},
    {"fan_ac", "Fan / AC", "Electrical", "fan", "Fan not working, AC leaking"},
    {"water_leak", "Water Leak", "Maintenance", "droplets", "Leaking pipe, ceiling seepage"},
    {"plumbing", "Washroom Plumbing", "Maintenance", "wrench", "Blocked drain, broken tap"},
    {"furniture", "Furniture", "Maintenance", "armchair", "Broken chair, damaged desk"},
    {"building", "Doors & Windows", "Maintenance", "door-open", "Broken lock, cracked glass"},
    {"wifi", "Wi-Fi / Internet", "IT Services", "wifi", "No signal, slow connection"},
    {"lab_it", "Computers & Projectors", "IT Services", "monitor", "Lab PC, multimedia projector"},
    {"cleanliness", "Cleanliness", "Housekeeping", "sparkles", "Dirty floor, unclean washroom"},
    {"waste", "Garbage & Waste", "Housekeeping", "trash-2", "Overflowing bin, litter"},
    {"safety", "Safety & Security", "Security", "shield", "Unsafe area, suspicious activity"},
    {"hostel", "Hostel Room", "Hostel Administration", "bed-double", "Room allocation, hostel facilities"},
    {"mess", "Mess & Water Cooler", "Hostel Administration", "utensils", "Food quality, cooler not cooling"},
};

const std::vector<Tag> TAGS = {
    {"academic", "Academic", "#3D7BE0", "building-2"},
    {"labs", "Labs", "#7C5CE0", "cpu"},
    {"hostel", "Hostels", "#D9468F", "bed-double"},
    {"food", "Food", "#F2711C", "utensils"},
    {"health", "Health", "#E5484D", "heart-pulse"},
    {"sports", "Sports", "#14A383", "trophy"},
    {"worship", "Worship", "#0E8A6B", "moon-star"},
    {"services", "Services", "#64748B", "landmark"},
};

const std::vector<Place> PLACES = {
    {"main_gate", "services", "Open 24 hours",
     "Main entrance from IJP Road, with visitor registration and the shuttle stop.",
     {"Visitor desk", "Shuttle stop", "Security"}},
    {"parking", "services", "6:00 AM – 10:00 PM",
     "Car and motorbike parking for students, staff and visitors.",
     {"Car park", "Bike stand", "EV charger"}},
    {"admin", "services", "Mon–Fri 8:30 AM – 4:30 PM",
     "Admissions, accounts, examinations and student affairs offices.",
     {"Student affairs", "Fee counter", "Wi-Fi", "Washrooms"}},
    {"auditorium", "services", "Event days",
     "Main hall for seminars, convocation and society events.",
     {"500 seats", "Stage", "Projector"}},
    {"cafeteria", "food", "8:00 AM – 8:00 PM",
     "Main cafeteria with indoor and lawn seating.",
     {"Meals", "Tea & coffee", "Wi-Fi", "Washrooms"}},
    {"medical", "health", "8:00 AM – 8:00 PM · on-call at night",
     "First aid, doctor on duty and basic medicines.",
     {"Doctor", "First aid", "Ambulance"}},
    {"acad_a", "academic", "8:00 AM – 6:00 PM",
     "Lecture rooms and the main lecture theatre for first-year classes.",
     {"Classrooms", "Lecture Theatre 1", "Wi-Fi", "Water cooler"}},
    {"library", "academic", "8:00 AM – 10:00 PM",
     "Quiet study, digital section and book lending. Exam week: open till midnight.",
     {"Reading hall", "Digital section", "Printing", "Wi-Fi"}},
    {"mosque", "worship", "All prayer times",
     "Campus mosque with separate ablution area.",
     {"Prayer hall", "Ablution", "Shoe racks"}},
    {"acad_b", "academic", "8:00 AM – 6:00 PM",
     "Classrooms for senior batches and faculty offices.",
     {"Classrooms", "Faculty offices", "Wi-Fi"}},
    {"exam", "academic", "Exam schedule",
     "Central examination halls. Bring your admit card.",
     {"Hall 1", "Hall 2", "Lockers"}},
    {"labs", "labs", "8:00 AM – 8:00 PM",
     "Engineering, electronics and computer labs.",
     {"Computer Lab 2", "Electronics Lab", "Printing", "Wi-Fi"}},
    {"hostel_a", "hostel", "Residents only after 11:00 PM",
     "Hostel A: rooms, common room and mess.",
     {"Mess", "Common room", "Laundry", "Wi-Fi"}},
    {"hostel_b", "hostel", "Residents only after 11:00 PM",
     "Hostel B: rooms, common room and mess.",
     {"Mess", "Common room", "Gym corner", "Wi-Fi"}},
    {"sports", "sports", "6:00 AM – 9:00 PM",
     "Gym and changing rooms beside the practice ground, tennis and hockey courts.",
     {"Gym", "Cricket ground", "Courts", "Changing rooms"}},
    {"residences", "hostel", "Residents and guests",
     "Faculty and staff housing colony at the north-west end, next to the main cricket ground.",
     {"Houses", "Community park", "North gate"}},
};

}  // namespace campus
