#include "database/SqliteConnection.hpp"
#include "SqliteStatement.hpp"
#include <utility>
namespace budgy::database {
SqliteConnection::SqliteConnection(const std::string& path) {
    if (path.empty() || path.find('\0') != std::string::npos)
        throw std::invalid_argument("Database path must be nonempty and contain no NUL");
    const int result = sqlite3_open_v2(path.c_str(), &database_,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    try {
        detail::checkSqlite(result);
        detail::checkSqlite(sqlite3_busy_timeout(database_, 1000));
        detail::checkSqlite(sqlite3_exec(database_, "PRAGMA foreign_keys = ON",
            nullptr, nullptr, nullptr));
        detail::Statement query(database_, "PRAGMA foreign_keys");
        if (!query.next() || query.integer(0) != 1)
            throw std::runtime_error("SQLite foreign keys unavailable");
    } catch (...) {
        sqlite3_close(database_);
        database_ = nullptr;
        throw;
    }
}
SqliteConnection::~SqliteConnection() { sqlite3_close(database_); }
SqliteConnection::SqliteConnection(SqliteConnection&& other) noexcept
    : database_(std::exchange(other.database_, nullptr)) {}
SqliteConnection& SqliteConnection::operator=(SqliteConnection&& other) noexcept {
    if (this != &other) {
        sqlite3_close(database_);
        database_ = std::exchange(other.database_, nullptr);
    }
    return *this;
}
bool SqliteConnection::isOpen() const noexcept { return database_ != nullptr; }
sqlite3* SqliteConnection::nativeConnection() {
    if (!database_) throw std::logic_error("Connection has been moved");
    return database_;
}
void SqliteConnection::verify() {
    detail::Statement query(nativeConnection(), "SELECT 1");
    if (!query.next() || query.integer(0) != 1)
        throw std::runtime_error("SQLite verification failed");
}
}
