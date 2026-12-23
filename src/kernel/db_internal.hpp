#pragma once
// Shared SQLite statement wrapper for ShujiDb translation units
#include "db.hpp"
#include <string>

namespace shuji::db_detail {

inline std::string col_text(sqlite3_stmt* st, int idx) {
    const unsigned char* p = sqlite3_column_text(st, idx);
    return p ? reinterpret_cast<const char*>(p) : std::string();
}

struct Stmt {
    sqlite3_stmt* s = nullptr;
    Stmt(sqlite3* db, const char* sql) {
        sqlite3_prepare_v2(db, sql, -1, &s, nullptr);
    }
    ~Stmt() {
        if (s) sqlite3_finalize(s);
    }
    explicit operator bool() const { return s != nullptr; }
    void bind_text(int i, const std::string& v) {
        sqlite3_bind_text(s, i, v.c_str(), static_cast<int>(v.size()), SQLITE_TRANSIENT);
    }
    void bind_int(int i, int64_t v) { sqlite3_bind_int64(s, i, v); }
    void bind_double(int i, double v) { sqlite3_bind_double(s, i, v); }
};

} // namespace shuji::db_detail
