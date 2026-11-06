#include "SqliteStatement.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>

namespace {
void applyMigration(sqlite3* database, const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot read migration file");
    const std::string sql{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    budgy::database::detail::checkSqlite(
        sqlite3_exec(database, sql.c_str(), nullptr, nullptr, nullptr));
}
}

// Administrative CLI only: migration files are trusted project code, not uploads.
int main(int argc, char** argv) {
    if (argc != 3 || std::string(argv[1]).empty()) {
        std::cerr << "Usage: budgy_db_init DATABASE_PATH SQL_DIRECTORY\n";
        return 2;
    }
    try {
        sqlite3* raw = nullptr;
        const int opened = sqlite3_open_v2(argv[1], &raw,
            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> database(raw, sqlite3_close);
        using namespace budgy::database::detail;
        checkSqlite(opened);
        checkSqlite(sqlite3_busy_timeout(raw, 1000));
        const std::filesystem::path directory(argv[2]);
        applyMigration(raw, directory / "001_transactions.sql");
        bool hasOwner = false;
        {
            Statement columns(raw, "PRAGMA table_info(transactions)");
            while (columns.next()) {
                if (columns.text(1) == "user_id") hasOwner = true;
            }
        }
        if (!hasOwner) applyMigration(raw, directory / "002_transaction_owners.sql");
        Statement schema(raw,
            "SELECT t.id, t.name, t.amount_cents, t.date, t.category_id, t.user_id, c.name "
            "FROM transactions t LEFT JOIN categories c ON c.id=t.category_id LIMIT 0");
        schema.next();
        // Fail on broken references instead of claiming a healthy deployment.
        Statement foreignKeys(raw, "PRAGMA foreign_key_check");
        if (foreignKeys.next()) throw std::runtime_error("Foreign key check failed");
        Statement integrity(raw, "PRAGMA integrity_check");
        if (!integrity.next() || integrity.text(0) != "ok")
            throw std::runtime_error("Database integrity check failed");
        std::cout << "SQLite schema ready; existing transactions preserved.\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
