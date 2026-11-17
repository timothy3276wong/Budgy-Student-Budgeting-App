#include "budgy/Database.h"
namespace budgy {
Database::Database(const std::string &path) {
  if (sqlite3_open_v2(path.c_str(), &db_, SQLITE_OPEN_READWRITE, nullptr) !=
      SQLITE_OK) {
    if (db_)
      sqlite3_close(db_);
    db_ = nullptr;
    throw DatabaseError("Cannot open existing database");
  }
  if (sqlite3_busy_timeout(db_, 3000) != SQLITE_OK ||
      sqlite3_exec(db_, "PRAGMA foreign_keys=ON", nullptr, nullptr, nullptr) !=
          SQLITE_OK) {
    sqlite3_close(db_);
    db_ = nullptr;
    throw DatabaseError("Cannot configure database");
  }
}
Database::~Database() { sqlite3_close(db_); }
Statement Database::prepare(const std::string &sql) {
  sqlite3_stmt *raw = nullptr;
  if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &raw, nullptr) != SQLITE_OK) {
    sqlite3_finalize(raw);
    throw DatabaseError("Cannot prepare database operation");
  }
  return Statement(raw, &sqlite3_finalize);
}
std::string Database::lastError() const { return sqlite3_errmsg(db_); }
int64_t Database::lastInsertId() const {
  return sqlite3_last_insert_rowid(db_);
}
int Database::changes() const { return sqlite3_changes(db_); }
} // namespace budgy
