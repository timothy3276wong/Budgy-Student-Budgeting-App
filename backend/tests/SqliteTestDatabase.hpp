#pragma once
#include <sqlite3.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>

// Each test owns a unique temporary directory; no application database is touched.
class SqliteTestDatabase {
public:
    SqliteTestDatabase() {
        std::random_device random;
        for (int attempt = 0; attempt < 20; ++attempt) {
            directory_ = std::filesystem::temp_directory_path() /
                ("budgy-sqlite-test-" + std::to_string(random()));
            if (std::filesystem::create_directory(directory_)) return;
        }
        throw std::runtime_error("Cannot create test directory");
    }
    ~SqliteTestDatabase() {
        std::error_code ignored;
        std::filesystem::remove_all(directory_, ignored);
    }
    SqliteTestDatabase(const SqliteTestDatabase&) = delete;
    SqliteTestDatabase& operator=(const SqliteTestDatabase&) = delete;
    std::string path() const { return (directory_ / "budgy.db").string(); }
    void execute(const std::string& sql) {
        sqlite3* database = nullptr;
        const int opened = sqlite3_open(path().c_str(), &database);
        const int result = opened == SQLITE_OK
            ? sqlite3_exec(database, sql.c_str(), nullptr, nullptr, nullptr) : opened;
        sqlite3_close(database);
        if (result != SQLITE_OK) throw std::runtime_error("Test SQL failed");
    }
    void migrate(const std::string& filename) {
        std::ifstream file(std::string(BUDGY_SQL_DIRECTORY) + "/" + filename);
        if (!file) throw std::runtime_error("Cannot read migration");
        execute({std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()});
    }
private:
    std::filesystem::path directory_;
};
