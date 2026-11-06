#pragma once
#include <string>
struct sqlite3;
namespace budgy::database {
// Connection belongs to one worker; repositories borrow it.
class SqliteConnection {
public:
    explicit SqliteConnection(const std::string& path);
    ~SqliteConnection();
    SqliteConnection(const SqliteConnection&) = delete;
    SqliteConnection& operator=(const SqliteConnection&) = delete;
    SqliteConnection(SqliteConnection&& other) noexcept;
    SqliteConnection& operator=(SqliteConnection&& other) noexcept;
    bool isOpen() const noexcept;
    void verify();
private:
    friend class TransactionRepository;
    sqlite3* nativeConnection();
    sqlite3* database_ = nullptr;
};
}
