#include "budgy/Database.h"

namespace budgy {

Database::Database(const std::string& path) {
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
        std::string msg = "Can't open DB: " + lastError();
        sqlite3_close(db_);   // sqlite3_open allocates a handle even when it fails
        db_ = nullptr;
        throw DatabaseError(msg);
    }
    sqlite3_exec(db_, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);
    createSchema();
}

Database::~Database() {
    sqlite3_close(db_);
}

void Database::createSchema() {
    char* err = nullptr;
    int rc = sqlite3_exec(db_,
        "CREATE TABLE IF NOT EXISTS categories ("
        "  id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE);"
        "CREATE TABLE IF NOT EXISTS transactions ("
        "  id INTEGER PRIMARY KEY, name TEXT NOT NULL,"
        "  amount_cents INTEGER NOT NULL, date TEXT NOT NULL,"
        "  category_id INTEGER REFERENCES categories(id));"
        // Default categories with fixed ids, so every machine has the same ones.
        // OR IGNORE: already-present rows are left alone on later runs.
        "INSERT OR IGNORE INTO categories (id, name) VALUES"
        "  (1, 'Income'), (2, 'Expenses'), (3, 'Student Fees'),"
        "  (4, 'Groceries'), (5, 'Housing');",
        nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::string msg = std::string("Can't set up schema: ") + (err ? err : "unknown error");
        sqlite3_free(err);
        sqlite3_close(db_);
        db_ = nullptr;
        throw DatabaseError(msg);
    }
}

Statement Database::prepare(const std::string& sql) {
    sqlite3_stmt* raw = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &raw, nullptr) != SQLITE_OK)
        throw DatabaseError(lastError());
    return Statement(raw, &sqlite3_finalize);
}

std::string Database::lastError() const {
    return sqlite3_errmsg(db_);
}

int64_t Database::lastInsertId() const {
    return sqlite3_last_insert_rowid(db_);
}

int Database::changes() const {
    return sqlite3_changes(db_);
}

} // namespace budgy
