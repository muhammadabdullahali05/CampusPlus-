// Demo data: accounts and about 120 realistic tickets spread over the last three weeks.
// All timestamps are relative to the moment of seeding, so the demo always looks current.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "engine.hpp"

namespace seed_data {
struct Person { std::string username, name, extra, title; };      // extra = reg no (students) or office (staff)
struct Showcase { std::string who, category, building, spot; int severity; double hours_ago; int extra; std::string final_state, text; };
extern const std::vector<Person> STUDENTS, STAFF, MONITORS;
extern const std::vector<std::string> EXTRA_STUDENTS;
extern const std::vector<std::pair<std::string, std::vector<std::string>>> TEXT, SPOT_HINTS;
extern const std::vector<Showcase> SHOWCASE;
}  // namespace seed_data

constexpr const char* DEMO_PASSWORD = "demo123";

// Fills an empty database. Returns false if users already exist.
bool seed(Engine& engine, unsigned rng_seed = 7);

// Adds accounts that newer versions expect (the Rector) to an existing database.
void ensure_accounts(Engine& engine);
