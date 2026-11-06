#include "database/TransactionRepository.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace budgy::database;

namespace {
// Synthetic identities demonstrate isolation, not authentication.
const std::string owner = "repository-demo-owner";
const std::string otherUser = "repository-demo-other";

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void writeDemo(TransactionRepository& repository) {
    // Never clear old data to make a demo appear successful.
    require(repository.list(owner).empty() && repository.list(otherUser).empty(),
            "Demo identities already have data. Use a fresh disposable demo database.");
    const auto saved = repository.create(owner,
        {"Demo groceries", std::nullopt, "2026-10-24", -4835});
    std::cout << "CREATE: id=" << saved.id << ", amount_cents=-4835\n";
    require(repository.find(owner, saved.id).has_value(), "Read-back failed");
    std::cout << "READ: owner can retrieve the transaction\n";

    require(!repository.find(otherUser, saved.id), "Cross-user read allowed");
    require(!repository.update(otherUser, saved.id, saved.fields), "Cross-user update allowed");
    require(!repository.remove(otherUser, saved.id), "Cross-user delete allowed");
    require(repository.list(otherUser).empty(), "Cross-user list leaked records");
    std::cout << "ISOLATION: another identity cannot read, update or delete it\n";

    const auto edited = repository.update(owner, saved.id,
        {"Demo groceries corrected", std::nullopt, "2026-10-24", -4500});
    require(edited && edited->fields.amountCents == -4500, "Update failed");
    std::cout << "UPDATE: amount_cents=-4500\n";

    bool rejected = false;
    try {
        repository.create(owner, {"Invalid date", std::nullopt, "2026-02-30", -100});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected && repository.list(owner).size() == 1, "Invalid input was not rejected");
    std::cout << "VALIDATION: invalid calendar date rejected without a new record\n";

    const auto disposable = repository.create(owner,
        {"Demo disposable row", std::nullopt, "2026-10-24", -100});
    require(repository.remove(owner, disposable.id), "Delete failed");
    require(!repository.find(owner, disposable.id), "Deleted record still visible");
    std::cout << "DELETE: disposable row removed; corrected transaction retained\n";
}

void readDemo(TransactionRepository& repository) {
    const auto records = repository.list(owner);
    require(records.size() == 1, "Expected one retained demo transaction");
    const auto& record = records.front();
    require(record.fields.name == "Demo groceries corrected" &&
            record.fields.amountCents == -4500 && record.fields.date == "2026-10-24" &&
            !record.fields.categoryId && record.categoryName == "Uncategorized",
            "Persisted transaction does not match the demo result");
    require(repository.list(otherUser).empty(), "Cross-user list leaked records");
    std::cout << "PERSISTENCE: corrected transaction survives a separate process\n"
              << "id=" << record.id << ", name=" << record.fields.name
              << ", amount_cents=" << record.fields.amountCents
              << ", date=" << record.fields.date << '\n';
}
}

int main(int argc, char** argv) {
    if (argc != 3 || (std::string(argv[1]) != "write" && std::string(argv[1]) != "read")) {
        std::cerr << "Usage: budgy_repository_demo write|read INITIALIZED_DEMO_DATABASE\n";
        return 2;
    }
    try {
        require(std::filesystem::is_regular_file(argv[2]),
                "Database must already exist. Initialize a disposable demo database first.");
        SqliteConnection connection(argv[2]);
        TransactionRepository repository(connection);
        if (std::string(argv[1]) == "write") writeDemo(repository);
        else readDemo(repository);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
