#pragma once
#include <cstdint>
#include <memory>
#include <mutex>
#include <sqlite3.h>
#include <stdexcept>
#include <string>
namespace budgy {
class DatabaseError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};
class QueryError : public DatabaseError {
public:
  using DatabaseError::DatabaseError;
};
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;
// Adapted from the team's transactions-db implementation. Schema/migrations are
// owned by budgy_db_init and FinanceStore, never silently recreated by a
// request.
class Database {
public:
  explicit Database(const std::string &path);
  ~Database();
  Database(const Database &) = delete;
  Database &operator=(const Database &) = delete;
  Statement prepare(const std::string &sql);
  std::string lastError() const;
  int64_t lastInsertId() const;
  int changes() const;
  std::mutex &mutex() { return mutex_; }

private:
  sqlite3 *db_ = nullptr;
  std::mutex mutex_;
};
} // namespace budgy
