// Thin SQLite wrapper: prepared statements with JSON values in and out.
#pragma once
#include <stdexcept>
#include <string>

#include "nlohmann/json.hpp"
#include "sqlite3.h"

using json = nlohmann::ordered_json;

class Db {
    sqlite3* h_ = nullptr;

    sqlite3_stmt* prepare(const std::string& sql, const json& args) {
        sqlite3_stmt* st = nullptr;
        if (sqlite3_prepare_v2(h_, sql.c_str(), -1, &st, nullptr) != SQLITE_OK)
            throw std::runtime_error(std::string("SQL error: ") + sqlite3_errmsg(h_) + " in " + sql);
        int i = 1;
        for (auto& a : args) {
            if (a.is_null()) sqlite3_bind_null(st, i);
            else if (a.is_boolean()) sqlite3_bind_int(st, i, a.get<bool>() ? 1 : 0);
            else if (a.is_number_integer()) sqlite3_bind_int64(st, i, a.get<long long>());
            else if (a.is_number()) sqlite3_bind_double(st, i, a.get<double>());
            else { std::string s = a.is_string() ? a.get<std::string>() : a.dump();
                   sqlite3_bind_text(st, i, s.c_str(), (int)s.size(), SQLITE_TRANSIENT); }
            ++i;
        }
        return st;
    }

public:
    explicit Db(const std::string& path) {
        if (sqlite3_open(path.c_str(), &h_) != SQLITE_OK) throw std::runtime_error("Cannot open database " + path);
        exec_script("PRAGMA foreign_keys = ON; PRAGMA journal_mode = WAL; PRAGMA synchronous = NORMAL;");
    }
    ~Db() { sqlite3_close(h_); }
    Db(const Db&) = delete;
    Db& operator=(const Db&) = delete;

    void exec_script(const std::string& sql) {
        char* err = nullptr;
        if (sqlite3_exec(h_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
            std::string m = err ? err : "unknown"; sqlite3_free(err);
            throw std::runtime_error("SQL error: " + m);
        }
    }
    // Run a statement; returns every row as a JSON object (column name -> value).
    json query(const std::string& sql, const json& args = json::array()) {
        sqlite3_stmt* st = prepare(sql, args);
        json rows = json::array();
        int rc;
        while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
            json row = json::object();
            int n = sqlite3_column_count(st);
            for (int c = 0; c < n; ++c) {
                const char* name = sqlite3_column_name(st, c);
                switch (sqlite3_column_type(st, c)) {
                    case SQLITE_INTEGER: row[name] = (long long)sqlite3_column_int64(st, c); break;
                    case SQLITE_FLOAT: row[name] = sqlite3_column_double(st, c); break;
                    case SQLITE_NULL: row[name] = nullptr; break;
                    default: row[name] = std::string((const char*)sqlite3_column_text(st, c), sqlite3_column_bytes(st, c));
                }
            }
            rows.push_back(std::move(row));
        }
        sqlite3_finalize(st);
        if (rc != SQLITE_DONE) throw std::runtime_error(std::string("SQL error: ") + sqlite3_errmsg(h_));
        return rows;
    }
    json one(const std::string& sql, const json& args = json::array()) {
        json r = query(sql, args);
        return r.empty() ? json() : r[0];
    }
    void exec(const std::string& sql, const json& args = json::array()) { query(sql, args); }
    long long last_id() const { return sqlite3_last_insert_rowid(h_); }
    void begin() { exec_script("BEGIN"); }
    void commit() { exec_script("COMMIT"); }
};
