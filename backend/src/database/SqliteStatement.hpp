#pragma once
#include <sqlite3.h>
#include <cstdint>
#include <stdexcept>
#include <string>
namespace budgy::database::detail {
// Avoid including SQL or user data in error messages.
inline void checkSqlite(int result) {
    if (result != SQLITE_OK)
        throw std::runtime_error("SQLite error code " + std::to_string(result));
}
class Statement {
public:
    Statement(sqlite3* database, const char* sql) {
        const int result = sqlite3_prepare_v2(database, sql, -1, &statement_, nullptr);
        if (result != SQLITE_OK) {
            sqlite3_finalize(statement_);
            checkSqlite(result);
        }
    }
    ~Statement() { sqlite3_finalize(statement_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    void bind(int index, const std::string& value) {
        checkSqlite(sqlite3_bind_text(statement_, index, value.data(),
            static_cast<int>(value.size()), SQLITE_TRANSIENT));
    }
    void bind(int index, std::int64_t value) {
        checkSqlite(sqlite3_bind_int64(statement_, index, value));
    }
    void bindNull(int index) { checkSqlite(sqlite3_bind_null(statement_, index)); }
    bool next() {
        const int result = sqlite3_step(statement_);
        if (result == SQLITE_ROW) return true;
        if (result == SQLITE_DONE) return false;
        checkSqlite(result);
        return false;
    }
    std::int64_t integer(int column) const { return sqlite3_column_int64(statement_, column); }
    bool isNull(int column) const { return sqlite3_column_type(statement_, column) == SQLITE_NULL; }
    std::string text(int column) const {
        const auto* value = sqlite3_column_text(statement_, column);
        if (!value) throw std::runtime_error("Unexpected SQLite NULL text");
        return {reinterpret_cast<const char*>(value),
            static_cast<std::size_t>(sqlite3_column_bytes(statement_, column))};
    }
private:
    sqlite3_stmt* statement_ = nullptr;
};
// Write plus read-back is one atomic operation.
class WriteTransaction {
public:
    explicit WriteTransaction(sqlite3* database) : database_(database) {
        checkSqlite(sqlite3_exec(database_, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr));
    }
    ~WriteTransaction() {
        if (!committed_) sqlite3_exec(database_, "ROLLBACK", nullptr, nullptr, nullptr);
    }
    WriteTransaction(const WriteTransaction&) = delete;
    WriteTransaction& operator=(const WriteTransaction&) = delete;
    void commit() {
        checkSqlite(sqlite3_exec(database_, "COMMIT", nullptr, nullptr, nullptr));
        committed_ = true;
    }
private:
    sqlite3* database_;
    bool committed_ = false;
};
}
