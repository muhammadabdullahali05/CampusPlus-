// Demo data tables for the seeder.
#include "seed.hpp"

namespace seed_data {

const std::vector<Person> STUDENTS = {{"ali", "Muhammad Abdullah Ali", "F25609048", ""}, {"faheem", "Abdullah Faheem Qasim", "F25609030", ""}, {"student", "Demo Student", "F25600001", ""}};
const std::vector<std::string> EXTRA_STUDENTS = {
    "Ayesha Khan", "Hamza Tariq", "Fatima Noor", "Bilal Ahmed", "Zainab Raza", "Usman Ghani",
    "Hira Siddiqui", "Saad Malik", "Mahnoor Iqbal", "Ali Hassan", "Areeba Shah", "Taha Qureshi",
    "Maryam Javed", "Daniyal Butt", "Iqra Aslam", "Omer Farooq", "Sana Rauf", "Haris Mehmood",
    "Laiba Anwar", "Fahad Akram", "Noor Fatima", "Rehan Zafar", "Amna Yousaf", "Shayan Ali",
};
const std::vector<Person> STAFF = {
    {"maintenance", "Engr. Usman Saeed", "Maintenance", "Maintenance Supervisor"},
    {"electrical", "Engr. Kamran Akhtar", "Electrical", "Electrical In-charge"},
    {"it", "Mr. Adeel Raza", "IT Services", "IT Support Lead"},
    {"housekeeping", "Mr. Nadeem Abbas", "Housekeeping", "Housekeeping Supervisor"},
    {"security", "Mr. Tariq Mehmood", "Security", "Chief Security Officer"},
    {"hostel", "Ms. Rabia Hameed", "Hostel Administration", "Hostel Warden"},
};
const std::vector<Person> MONITORS = {{"monitor", "Dr. Imran Haider", "", "Director Facilities (Faculty Monitor)"}};

const std::vector<std::pair<std::string, std::vector<std::string>>> TEXT = {
    {"lights", {
        "Two tube lights are fused and the area is very dark after Maghrib.",
        "The bulb outside the room keeps flickering and has now stopped working.",
        "Half of the ceiling lights are not working, making it hard to read.",
    }},
    {"power", {
        "No electricity since morning; sockets and lights are both dead.",
        "Breaker trips every time the AC is switched on, power goes off in the whole wing.",
        "Power fluctuation is damaging chargers; voltage drops every few minutes.",
    }},
    {"fan_ac", {
        "The ceiling fan makes a loud noise and wobbles dangerously.",
        "AC is leaking water onto the floor and not cooling at all.",
        "Two fans are not working; the room is extremely hot during class.",
    }},
    {"water_leak", {
        "Water is leaking from the ceiling near the electrical sockets. Floor is wet and slippery.",
        "A pipe under the sink has burst and water is spreading into the corridor.",
        "Seepage in the wall after rain; water is dripping onto the desks.",
    }},
    {"plumbing", {
        "The washroom drain is blocked and water is overflowing.",
        "Taps are broken and water keeps running all day.",
        "Flush is not working in two of the cubicles.",
    }},
    {"furniture", {
        "Several chairs have broken arms and one is completely unusable.",
        "The desk in the front row is broken and has sharp edges.",
        "The whiteboard stand has collapsed and is lying on the floor.",
    }},
    {"building", {
        "The main door lock is broken so the room cannot be locked.",
        "A window glass is cracked and may fall out.",
        "The door hinge is loose; the door does not close properly.",
    }},
    {"wifi", {
        "Wi-Fi is not connecting at all; the access point light is off.",
        "Internet is extremely slow, cannot open the LMS or submit assignments.",
        "Wi-Fi keeps disconnecting every few minutes during online quizzes.",
    }},
    {"lab_it", {
        "The multimedia projector shows no display; the lecture could not continue.",
        "Five lab computers do not boot and show a disk error.",
        "The projector remote and HDMI cable are missing.",
    }},
    {"cleanliness", {
        "The washroom has not been cleaned today and smells very bad.",
        "Floor is very dirty with mud and wrappers after the event.",
        "Dust and cobwebs everywhere; nobody has cleaned this area for days.",
    }},
    {"waste", {
        "Dustbins are overflowing and garbage is spread on the floor.",
        "Food waste has been left outside and is attracting stray cats.",
        "No dustbin is available in this area; litter keeps piling up.",
    }},
    {"safety", {
        "The emergency exit is blocked by stored furniture.",
        "Street light is off and the path is completely dark at night; feels unsafe.",
        "Unknown people were seen loitering near the area late in the evening.",
    }},
    {"hostel", {
        "The room door lock is jammed and the cupboard hinge is broken.",
        "Mattresses in the room are torn and need replacement.",
        "Hot water is not available in the hostel since two days.",
    }},
    {"mess", {
        "The water cooler is not cooling and the water is warm.",
        "Food served at dinner was stale; several students felt unwell.",
        "The water cooler filter has not been changed and the water tastes bad.",
    }},
};

// where each kind of problem plausibly happens (substring of the spot name)
const std::vector<std::pair<std::string, std::vector<std::string>>> SPOT_HINTS = {
    {"plumbing", {"Washrooms", "Ablution", "Changing", "Kitchen"}},
    {"cleanliness", {"Washrooms", "Dining", "Corridor", "Common", "Hall", "Prayer", "Waiting", "Gate"}},
    {"waste", {"Dining", "Kitchen", "Corridor", "Car Park", "Ground", "Gate", "Mess", "Common"}},
    {"lab_it", {"Lab", "Room", "Lecture", "Digital", "Hall", "Stage", "Accounts"}},
    {"hostel", {"Room 110", "Room 214", "Common Room"}},
    {"mess", {"Mess"}},
    {"fan_ac", {"Room", "Lab", "Hall", "Lecture", "Office", "Clinic", "Reception", "Gym", "Dining", "Common"}},
    {"furniture", {"Room", "Lab", "Hall", "Lecture", "Office", "Reception", "Dining", "Common", "Waiting", "Lounge"}},
    {"safety", {"Gate", "Car Park", "Bike", "Ground", "Corridor", "Common", "Stage"}},
    {"water_leak", {"Washrooms", "Lab", "Kitchen", "Room", "Corridor", "Ablution", "Hall", "Changing"}},
};

const std::vector<Showcase> SHOWCASE = {
    {"faheem", "water_leak", "labs", "Lab 3", 4, 2.5, 4, "In Progress",
     "Water is leaking from the ceiling right above the electrical panel in Lab 3. The floor is wet and the lab is in use."},
    {"ali", "power", "hostel_b", "Room 214", 3, 30, 6, "Open",
     "No electricity in the second floor rooms of Hostel B since last night. Students cannot charge laptops before exams."},
    {"student", "wifi", "library", "Reading Hall", 3, 6, 9, "Assigned",
     "Wi-Fi in the Reading Hall is down. Nobody can access the digital library or the LMS."},
    {"faheem", "lights", "acad_a", "Corridor (1st Floor)", 1, 20, 2, "Open",
     "Bulb in the first floor corridor is broken; the corridor is dark in the evening."},
    {"ali", "fan_ac", "acad_b", "Class Room 12", 2, 52, 0, "Resolved",
     "The ceiling fan in Class Room 12 is making a loud noise and wobbling while it runs."},
    {"ali", "plumbing", "admin", "Washrooms", 2, 180, 1, "Closed",
     "The washroom drain in the Admin Block is blocked and water is overflowing onto the floor."},
    {"ali", "lab_it", "labs", "Computer Lab 2", 3, 3, 1, "Open",
     "The multimedia projector in Computer Lab 2 is not turning on; our DSA lab could not start."},
    {"student", "safety", "sports", "Cricket Ground", 3, 40, 3, "Open",
     "The flood lights near the cricket ground pathway are off and the path is completely dark at night."},
    {"faheem", "mess", "hostel_a", "Mess", 2, 90, 5, "Open",
     "The water cooler in the Hostel A mess is not cooling; students are drinking warm water."},
    {"student", "cleanliness", "cafeteria", "Dining Hall", 2, 8, 2, "Open",
     "Tables in the dining hall have not been cleaned since lunch and the floor is sticky."},
};

}  // namespace seed_data
