"""Campus configuration: buildings, team bases, walkways, offices and categories.

The campus map follows the real NUTECH University site on IJP Road, Islamabad.
The boundary, internal roads and sports pitches come from OpenStreetMap
(© OpenStreetMap contributors, ODbL); building footprints were traced by hand
from satellite imagery. Building names are indicative, for the demo.

Everything is stored in metres in a frame aligned with the campus: u runs
along the campus from the IJP Road edge (u = 0) to the north-west end, and w
runs across it from the western road (w = 0) to the eastern tree belt. The
browser map is that frame rotated so the campus lies horizontally
(about 1.3 px per metre), and walking distances (edge weights) are computed
from the same coordinates, so the picture and the graph always agree.
"""
import math

# ---------------- geo frame (OpenStreetMap corners of the campus) ----------------
_LAT0, _LON0 = 33.6280, 73.0110
_KX, _KY = math.cos(math.radians(_LAT0)) * 111320, 110540
_SW, _NW = (33.62504, 73.01148), (33.63022, 73.00757)


def _m(lat, lon):
    return (lon - _LON0) * _KX, (lat - _LAT0) * _KY


_sw, _nw = _m(*_SW), _m(*_NW)
_L = math.hypot(_nw[0] - _sw[0], _nw[1] - _sw[1])
_EU = ((_nw[0] - _sw[0]) / _L, (_nw[1] - _sw[1]) / _L)       # unit vector along the campus (towards NW)
_EW = (_EU[1], -_EU[0])                                       # unit vector across it (towards NE)

MAP_W, MAP_H, SCALE = 1040, 520, 1.3                          # SVG size, px per metre
_X0, _Y0, _U1, _W1 = 30, 60, 700, 306


def latlon_uw(lat, lon):
    x, y = _m(lat, lon)
    dx, dy = x - _sw[0], y - _sw[1]
    return dx * _EU[0] + dy * _EU[1], dx * _EW[0] + dy * _EW[1]


def uw_xy(u, w):
    return round(_X0 + (_U1 - u) * SCALE, 1), round(_Y0 + (_W1 - w) * SCALE, 1)


def latlon_xy(lat, lon):
    return uw_xy(*latlon_uw(lat, lon))


# id: (name, u, w, critical, spots)   positions in metres (see module docstring)
_B = {
    "main_gate":  ("Main Gate", 4, 150, False, ["Gate Area", "Visitor Lounge"]),
    "parking":    ("Parking", 30, 96, False, ["Car Park", "Bike Stand"]),
    "acad_a":     ("Academic Block A", 76, 41, False, ["Room 101", "Room 204", "Lecture Theatre 1", "Corridor (1st Floor)", "Washrooms"]),
    "admin":      ("Admin Block", 104, 100, False, ["Reception", "Accounts Office", "Corridor", "Washrooms"]),
    "acad_b":     ("Academic Block B", 65, 201, False, ["Class Room 12", "Class Room 18", "Corridor", "Washrooms"]),
    "exam":       ("Examination Hall", 65, 257, True, ["Hall 1", "Hall 2"]),
    "medical":    ("Medical Centre", 169, 27, True, ["Clinic", "Waiting Area"]),
    "auditorium": ("Auditorium", 168, 261, False, ["Main Hall", "Stage", "Green Room"]),
    "cafeteria":  ("Cafeteria", 226, 52, False, ["Dining Hall", "Kitchen", "Washrooms"]),
    "library":    ("Library", 240, 133, False, ["Reading Hall", "Ground Floor", "Digital Section", "Washrooms"]),
    "labs":       ("Engineering Labs", 235, 218, True, ["Lab 1", "Lab 3", "Computer Lab 2", "Electronics Lab"]),
    "hostel_a":   ("Hostel A", 304, 45, False, ["Room 110", "Common Room", "Washrooms", "Mess"]),
    "mosque":     ("Mosque", 316, 118, False, ["Prayer Hall", "Ablution Area"]),
    "hostel_b":   ("Hostel B", 384, 181, False, ["Room 214", "Common Room", "Washrooms", "Mess"]),
    "sports":     ("Sports Complex", 440, 190, False, ["Gym", "Cricket Ground", "Changing Rooms"]),
    "residences": ("Faculty Residences", 615, 88, False, ["Street 1", "Street 3", "Community Park"]),
}

# id: (name, u, w, office)
_T = {
    "tb_sec":     ("Security Office", 14, 182, "Security"),
    "tb_sec_e":   ("Security Post North Gate", 676, 40, "Security"),
    "tb_maint_s": ("Maintenance Store", 128, 16, "Maintenance"),
    "tb_maint_n": ("Maintenance Workshop", 340, 236, "Maintenance"),
    "tb_elec_n":  ("Electrical Sub-station", 282, 288, "Electrical"),
    "tb_elec_w":  ("Electrical Workshop", 520, 52, "Electrical"),
    "tb_it":      ("IT Help Desk", 112, 150, "IT Services"),
    "tb_it_lab":  ("IT Lab Support", 200, 190, "IT Services"),
    "tb_house":   ("Housekeeping Store", 196, 92, "Housekeeping"),
    "tb_house_e": ("Housekeeping Unit East", 116, 290, "Housekeeping"),
    "tb_warden":  ("Hostel Warden Office", 350, 74, "Hostel Administration"),
}

BUILDINGS = {k: (n, *uw_xy(u, w), c, s) for k, (n, u, w, c, s) in _B.items()}
TEAM_BASES = {k: (n, *uw_xy(u, w), o) for k, (n, u, w, o) in _T.items()}

# Footpaths between neighbouring places (undirected). Weights come from walk_distance().
WALKWAYS = [
    ("main_gate", "tb_sec"), ("main_gate", "parking"), ("main_gate", "acad_b"), ("main_gate", "tb_it"),
    ("parking", "acad_a"), ("parking", "admin"), ("tb_sec", "acad_b"), ("tb_sec", "exam"),
    ("acad_a", "admin"), ("acad_a", "tb_maint_s"), ("acad_a", "medical"), ("tb_maint_s", "medical"),
    ("admin", "tb_it"), ("admin", "medical"), ("admin", "tb_house"), ("tb_it", "acad_b"),
    ("acad_b", "exam"), ("exam", "tb_house_e"), ("tb_house_e", "auditorium"), ("acad_b", "tb_it_lab"),
    ("tb_it", "tb_it_lab"), ("tb_it_lab", "auditorium"), ("tb_it_lab", "labs"), ("tb_it_lab", "library"),
    ("auditorium", "labs"), ("medical", "tb_house"), ("medical", "cafeteria"), ("tb_house", "cafeteria"),
    ("tb_house", "library"), ("cafeteria", "hostel_a"), ("cafeteria", "library"), ("library", "mosque"),
    ("library", "labs"), ("labs", "tb_elec_n"), ("labs", "tb_maint_n"), ("tb_elec_n", "tb_maint_n"),
    ("hostel_a", "tb_warden"), ("hostel_a", "mosque"), ("mosque", "tb_warden"), ("mosque", "hostel_b"),
    ("tb_maint_n", "hostel_b"), ("hostel_b", "sports"), ("tb_warden", "tb_elec_w"), ("sports", "tb_elec_w"),
    ("tb_elec_w", "residences"), ("sports", "residences"), ("residences", "tb_sec_e"),
]

# ---------------- base map geometry (OpenStreetMap, converted to map px) ----------------
_OSM_BOUNDARY = [(33.62504, 73.01148), (33.62661, 73.0142), (33.63181, 73.01009), (33.63022, 73.00757)]
_OSM_ROADS = {
    "svc_main": [(33.63023, 73.00747), (33.63007, 73.00761), (33.6298, 73.00783), (33.6289, 73.00856), (33.62768, 73.00954),
                 (33.62707, 73.01003), (33.62666, 73.01029), (33.62658, 73.01058), (33.62662, 73.0108), (33.62669, 73.01093),
                 (33.62713, 73.01157), (33.62719, 73.0117), (33.62711, 73.01178)],
    "svc_a": [(33.62711, 73.01178), (33.62705, 73.01165), (33.62668, 73.01098), (33.62665, 73.01085)],
    "svc_b": [(33.6257, 73.01294), (33.62609, 73.01257), (33.62705, 73.01165), (33.62713, 73.01157)],
    "svc_c": [(33.6289, 73.00856), (33.6299, 73.01021), (33.62995, 73.01021)],
    "svc_d": [(33.63112, 73.00928), (33.63155, 73.01005)],
    "svc_e": [(33.62995, 73.01021), (33.63083, 73.00947), (33.63105, 73.00929), (33.63112, 73.00928)],
    "svc_f": [(33.6298, 73.00783), (33.63033, 73.0087), (33.63083, 73.00947)],
    "svc_g": [(33.63007, 73.00761), (33.63041, 73.00823), (33.63057, 73.00852)],
    "svc_h": [(33.63078, 73.00831), (33.63031, 73.00749), (33.63023, 73.00747)],
    "svc_i": [(33.63033, 73.0087), (33.63057, 73.00852), (33.63076, 73.00836), (33.63078, 73.00831)],
    "svc_j": [(33.62768, 73.00954), (33.62833, 73.01058), (33.62893, 73.01155)],
    "svc_k": [(33.62609, 73.01257), (33.62603, 73.01248), (33.62588, 73.0123), (33.62575, 73.01208), (33.62565, 73.01198),
              (33.6255, 73.01183), (33.62531, 73.0115), (33.6253, 73.01141), (33.62583, 73.01097)],
}
_OSM_OUTER = {
    "IJP Road": [(33.62346, 73.00961), (33.62389, 73.01044), (33.62468, 73.01192), (33.62486, 73.01228), (33.62524, 73.01303), (33.62621, 73.01487)],
    "Service Road": [(33.62481, 73.0114), (33.62513, 73.01198), (33.62532, 73.01225), (33.62562, 73.01277), (33.62574, 73.01302), (33.6265, 73.01453)],
    "West Road": [(33.62481, 73.0114), (33.62532, 73.01108), (33.62588, 73.01064), (33.62663, 73.01006), (33.62689, 73.0099), (33.62713, 73.00943), (33.62882, 73.00604)],
}
_OSM_PITCHES = {
    "Cricket Ground": [(33.63095, 73.00947), (33.63042, 73.00992), (33.6309, 73.01075), (33.63141, 73.01029), (33.63147, 73.01012), (33.63107, 73.00937)],
    "Practice Ground": [(33.62955, 73.01013), (33.62907, 73.01051), (33.62858, 73.00976), (33.62907, 73.00932)],
    "Tennis": [(33.62958, 73.01026), (33.62964, 73.01036), (33.62942, 73.01054), (33.62935, 73.01044)],
    "Hockey": [(33.62929, 73.01042), (33.62954, 73.01084), (33.62935, 73.011), (33.6291, 73.01057)],
}


def _pts(seq):
    return [list(latlon_xy(a, b)) for a, b in seq]


def geometry():
    """Everything the browser needs to draw the real campus base map."""
    n0, n1 = latlon_xy(33.6280, 73.0110), latlon_xy(33.6285, 73.0110)
    north = (n1[0] - n0[0], n1[1] - n0[1])
    ln = math.hypot(*north)
    return {
        "w": MAP_W, "h": MAP_H, "scale": SCALE,
        "boundary": _pts(_OSM_BOUNDARY),
        "roads": [{"id": k, "pts": _pts(v)} for k, v in _OSM_ROADS.items()],
        "outer": [{"name": k, "pts": _pts(v)} for k, v in _OSM_OUTER.items()],
        "pitches": [{"name": k, "pts": _pts(v)} for k, v in _OSM_PITCHES.items()],
        "garden": {"c": list(uw_xy(150, 194)), "r": 32 * SCALE},
        "open_ground": [list(uw_xy(u, w)) for u, w in ((275, 232), (322, 232), (330, 270), (282, 286))],
        "north": [round(north[0] / ln, 4), round(north[1] / ln, 4)],
        "houses": [list(uw_xy(u, w)) for u in range(574, 660, 14) for w in range(62, 118, 13)
                   if not (604 <= u <= 626 and 75 <= w <= 101)],
        "footprints": {k: _FOOT[k] for k in _B},
        "credit": "Base map © OpenStreetMap contributors",
    }


# footprint size in metres (along, across) and label side for each building
_FOOT_M = {
    "main_gate": (12, 26), "parking": (34, 28), "acad_a": (58, 40), "admin": (44, 34), "acad_b": (60, 22),
    "exam": (50, 24), "medical": (26, 18), "auditorium": (36, 30), "cafeteria": (34, 24), "library": (40, 26),
    "labs": (74, 26), "hostel_a": (56, 18), "mosque": (24, 22), "hostel_b": (64, 22), "sports": (34, 22),
    "residences": (96, 70),
}
_FOOT = {k: [round(a * SCALE, 1), round(b * SCALE, 1)] for k, (a, b) in _FOOT_M.items()}

OFFICES = ["Maintenance", "Electrical", "IT Services", "Housekeeping", "Security", "Hostel Administration"]

# key: (label, office, icon, hint)
CATEGORIES = {
    "lights":      ("Lights & Bulbs", "Electrical", "lightbulb", "Fused bulb, flickering tube light"),
    "power":       ("Power Outage", "Electrical", "zap", "No electricity, tripped breaker"),
    "fan_ac":      ("Fan / AC", "Electrical", "fan", "Fan not working, AC leaking"),
    "water_leak":  ("Water Leak", "Maintenance", "droplets", "Leaking pipe, ceiling seepage"),
    "plumbing":    ("Washroom Plumbing", "Maintenance", "wrench", "Blocked drain, broken tap"),
    "furniture":   ("Furniture", "Maintenance", "armchair", "Broken chair, damaged desk"),
    "building":    ("Doors & Windows", "Maintenance", "door-open", "Broken lock, cracked glass"),
    "wifi":        ("Wi-Fi / Internet", "IT Services", "wifi", "No signal, slow connection"),
    "lab_it":      ("Computers & Projectors", "IT Services", "monitor", "Lab PC, multimedia projector"),
    "cleanliness": ("Cleanliness", "Housekeeping", "sparkles", "Dirty floor, unclean washroom"),
    "waste":       ("Garbage & Waste", "Housekeeping", "trash-2", "Overflowing bin, litter"),
    "safety":      ("Safety & Security", "Security", "shield", "Unsafe area, suspicious activity"),
    "hostel":      ("Hostel Room", "Hostel Administration", "bed-double", "Room allocation, hostel facilities"),
    "mess":        ("Mess & Water Cooler", "Hostel Administration", "utensils", "Food quality, cooler not cooling"),
}

SEVERITY = {1: "Low", 2: "Medium", 3: "High", 4: "Critical"}
SLA_HOURS = {4: 4, 3: 24, 2: 72, 1: 168}
LEVELS = {1: "Responsible office", 2: "Head of office", 3: "Faculty monitor"}

OPEN_STATES = ("Open", "Assigned", "In Progress", "Reopened")
ALL_STATES = ("Open", "Assigned", "In Progress", "Resolved", "Closed", "Reopened")


def node_pos(node_id):
    if node_id in BUILDINGS:
        b = BUILDINGS[node_id]
        return b[1], b[2]
    t = TEAM_BASES[node_id]
    return t[1], t[2]


def node_name(node_id):
    if node_id in BUILDINGS:
        return BUILDINGS[node_id][0]
    return TEAM_BASES[node_id][0]


def walk_distance(u, v):
    (x1, y1), (x2, y2) = node_pos(u), node_pos(v)
    metres = math.hypot(x2 - x1, y2 - y1) / SCALE * 1.15                    # 15% for real paths
    return int(round(metres / 5.0) * 5)                                     # rounded to 5 m


def location_label(building_id, spot):
    return f"{BUILDINGS[building_id][0]} · {spot}"


def all_locations():
    for bid, (name, _, _, _, spots) in BUILDINGS.items():
        for s in spots:
            yield bid, s, f"{name} · {s}"


# ----------------------------------------------------------------------
# Campus Guide: place details for student wayfinding (hours and facilities are indicative)
# ----------------------------------------------------------------------
TAGS = {
    "academic": ("Academic", "#3D7BE0", "building-2"),
    "labs": ("Labs", "#7C5CE0", "cpu"),
    "hostel": ("Hostels", "#D9468F", "bed-double"),
    "food": ("Food", "#F2711C", "utensils"),
    "health": ("Health", "#E5484D", "heart-pulse"),
    "sports": ("Sports", "#14A383", "trophy"),
    "worship": ("Worship", "#0E8A6B", "moon-star"),
    "services": ("Services", "#64748B", "landmark"),
}

# id: (tag, footprint w, h, hours, description, amenities)
PLACES = {
    "main_gate": ("services", 74, 40, "Open 24 hours", "Main entrance from IJP Road, with visitor registration and the shuttle stop.",
                  ["Visitor desk", "Shuttle stop", "Security"]),
    "parking": ("services", 110, 62, "6:00 AM – 10:00 PM", "Car and motorbike parking for students, staff and visitors.",
                ["Car park", "Bike stand", "EV charger"]),
    "admin": ("services", 118, 66, "Mon–Fri 8:30 AM – 4:30 PM", "Admissions, accounts, examinations and student affairs offices.",
              ["Student affairs", "Fee counter", "Wi-Fi", "Washrooms"]),
    "auditorium": ("services", 112, 70, "Event days", "Main hall for seminars, convocation and society events.",
                   ["500 seats", "Stage", "Projector"]),
    "cafeteria": ("food", 110, 62, "8:00 AM – 8:00 PM", "Main cafeteria with indoor and lawn seating.",
                  ["Meals", "Tea & coffee", "Wi-Fi", "Washrooms"]),
    "medical": ("health", 96, 56, "8:00 AM – 8:00 PM · on-call at night", "First aid, doctor on duty and basic medicines.",
                ["Doctor", "First aid", "Ambulance"]),
    "acad_a": ("academic", 140, 70, "8:00 AM – 6:00 PM", "Lecture rooms and the main lecture theatre for first-year classes.",
               ["Classrooms", "Lecture Theatre 1", "Wi-Fi", "Water cooler"]),
    "library": ("academic", 120, 72, "8:00 AM – 10:00 PM", "Quiet study, digital section and book lending. Exam week: open till midnight.",
                ["Reading hall", "Digital section", "Printing", "Wi-Fi"]),
    "mosque": ("worship", 96, 62, "All prayer times", "Campus mosque with separate ablution area.",
               ["Prayer hall", "Ablution", "Shoe racks"]),
    "acad_b": ("academic", 134, 68, "8:00 AM – 6:00 PM", "Classrooms for senior batches and faculty offices.",
               ["Classrooms", "Faculty offices", "Wi-Fi"]),
    "exam": ("academic", 120, 66, "Exam schedule", "Central examination halls. Bring your admit card.",
             ["Hall 1", "Hall 2", "Lockers"]),
    "labs": ("labs", 140, 74, "8:00 AM – 8:00 PM", "Engineering, electronics and computer labs.",
             ["Computer Lab 2", "Electronics Lab", "Printing", "Wi-Fi"]),
    "hostel_a": ("hostel", 112, 76, "Residents only after 11:00 PM", "Hostel A: rooms, common room and mess.",
                 ["Mess", "Common room", "Laundry", "Wi-Fi"]),
    "hostel_b": ("hostel", 112, 76, "Residents only after 11:00 PM", "Hostel B: rooms, common room and mess.",
                 ["Mess", "Common room", "Gym corner", "Wi-Fi"]),
    "sports": ("sports", 126, 80, "6:00 AM – 9:00 PM", "Gym and changing rooms beside the practice ground, tennis and hockey courts.",
               ["Gym", "Cricket ground", "Courts", "Changing rooms"]),
    "residences": ("hostel", 120, 90, "Residents and guests", "Faculty and staff housing colony at the north-west end, next to the main cricket ground.",
                   ["Houses", "Community park", "North gate"]),
}
