#include "database/TransactionRepository.hpp"
#include "SqliteTestDatabase.hpp"
#include <iostream>
using namespace budgy::database;
namespace {
int checks = 0;
void require(bool condition) {
    ++checks;
    if (!condition) throw std::runtime_error("Repository assertion failed");
}
template<class Exception, class Action>
void rejects(Action action) {
    bool rejected = false;
    try { action(); } catch (const Exception&) { rejected = true; }
    require(rejected);
}
}
int main() {
    try {
        SqliteTestDatabase fixture;
        fixture.migrate("001_transactions.sql");
        fixture.execute("INSERT INTO categories VALUES (1, 'Food');"
            "INSERT INTO transactions VALUES (1, 'Legacy', -100, '2026-01-01', 1);");
        fixture.migrate("002_transaction_owners.sql");
        // Verify legacy values survived; this query throws if the expected row is absent.
        fixture.execute("CREATE TEMP TABLE assertion (ok INTEGER CHECK(ok = 1));"
            "INSERT INTO assertion SELECT count(*) FROM transactions "
            "WHERE id=1 AND name='Legacy' AND amount_cents=-100 AND date='2026-01-01' "
            "AND category_id=1 AND user_id IS NULL;");
        SqliteConnection connection(fixture.path());
        TransactionRepository repository(connection);
        require(repository.list("alice").empty());
        require(!repository.find("alice", 1));
        TransactionInput input{"McDonald's; DROP TABLE transactions; --", 1, "2026-10-10", -4835};
        const auto first = repository.create("alice", input);
        require(first.fields.name == input.name && first.fields.amountCents == -4835);
        require(first.fields.categoryId == 1 && first.categoryName == "Food");
        require(first.fields.date == input.date);
        input.categoryId = std::nullopt;
        const auto second = repository.create("alice", input);
        require(!second.fields.categoryId && second.categoryName == "Uncategorized");
        input.date = "2026-10-09";
        const auto third = repository.create("alice", input);
        require(repository.list("alice")[0].id == second.id);
        require(repository.list("alice", 1, 1)[0].id == first.id);
        require(repository.list("alice", 1, 2)[0].id == third.id);
        require(repository.list("alice", 1, 99).empty());
        require(!repository.find("bob", first.id));
        require(!repository.update("bob", first.id, input));
        require(!repository.remove("bob", first.id));
        require(repository.list("bob").empty());
        input.date = "2024-02-29";
        input.amountCents = kMaxAmountCents;
        const auto updated = repository.update("alice", first.id, input);
        require(updated && updated->fields.amountCents == kMaxAmountCents);
        require(updated->fields.date == "2024-02-29" && !updated->fields.categoryId);
        {
            SqliteConnection reopened(fixture.path());
            TransactionRepository persisted(reopened);
            require(persisted.find("alice", first.id)->fields.amountCents == kMaxAmountCents);
        }
        input.categoryId = 999;
        rejects<std::runtime_error>([&] { repository.create("alice", input); });
        rejects<std::runtime_error>([&] { repository.update("alice", first.id, input); });
        require(repository.list("alice").size() == 3);
        require(!repository.find("alice", first.id)->fields.categoryId);
        input.categoryId = 1;
        require(repository.update("alice", first.id, input)->fields.categoryId == 1);
        rejects<std::invalid_argument>([&] { repository.find("", first.id); });
        rejects<std::invalid_argument>([&] { repository.find("alice", 0); });
        rejects<std::invalid_argument>([&] { repository.list("alice", 0); });
        rejects<std::invalid_argument>([&] { repository.list("alice", 101); });
        rejects<std::invalid_argument>([&] { repository.list("alice", 1, -1); });
        input.date = "2026-02-29";
        rejects<std::invalid_argument>([&] { repository.update("alice", first.id, input); });
        require(repository.find("alice", first.id)->fields.date == "2024-02-29");
        require(repository.remove("alice", first.id));
        require(!repository.remove("alice", first.id));
        require(!repository.find("alice", first.id));
        input.date = "2026-10-10";
        require(!repository.update("alice", first.id, input));
        // Concurrent writers get an error, then can retry after the lock is released.
        sqlite3* lock = nullptr;
        require(sqlite3_open(fixture.path().c_str(), &lock) == SQLITE_OK);
        const int locked = sqlite3_exec(lock, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr);
        bool busy = false;
        try { repository.create("alice", input); }
        catch (const std::runtime_error&) { busy = true; }
        sqlite3_exec(lock, "ROLLBACK", nullptr, nullptr, nullptr);
        sqlite3_close(lock);
        require(locked == SQLITE_OK && busy);
        require(repository.create("alice", input).id > 0);
        require(repository.create("user' OR 1=1 --", input).id > 0);
        require(repository.list("user' OR 1=1 --").size() == 1);
        SqliteConnection moved(std::move(connection));
        rejects<std::logic_error>([&] { repository.list("alice"); });
        moved.verify();
        std::cout << checks << " repository checks plus legacy migration passed\n";
    } catch (const std::exception& error) {
        std::cerr << "Check " << checks << ": " << error.what() << '\n';
        return 1;
    }
}
