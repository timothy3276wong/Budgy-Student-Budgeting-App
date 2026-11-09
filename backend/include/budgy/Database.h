#pragma once

#include <sqlite3.h>
#include <cstdint>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>

namespace budgy {

// Something went wrong talking to SQLite (couldn't open, couldn't prepare a query, ...)
class DatabaseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// A query ran but SQLite rejected it, e.g. "FOREIGN KEY constraint failed".
// Usually caused by bad input, so routes turn this into a 400.
class QueryError : public DatabaseError {
public:
    using DatabaseError::DatabaseError;
};

// A prepared statement that finalizes itself when it goes out of scope,
// so an early return or exception can never leak it.
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

// Owns the single SQLite connection. Creates the schema and default
// categories on construction. Repositories lock mutex() around each query
// because Crow handles requests on several threads.
class Database {
public:
    explicit Database(const std::string& path);   // throws DatabaseError
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    Statement prepare(const std::string& sql);    // throws DatabaseError

    std::string lastError() const;
    int64_t lastInsertId() const;
    int changes() const;                          // rows changed by the last statement

    std::mutex& mutex() { return mutex_; }

private:
    void createSchema();

    sqlite3* db_ = nullptr;
    std::mutex mutex_;
};

} // namespace budgy
