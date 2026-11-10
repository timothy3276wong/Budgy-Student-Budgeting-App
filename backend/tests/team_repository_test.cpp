#include "SqliteTestDatabase.hpp"
#include "budgy/CategoryRepository.h"
#include "budgy/TransactionRepository.h"
#include <iostream>
#include <stdexcept>
static void require(bool ok) {
  if (!ok)
    throw std::runtime_error("Team repository assertion failed");
}
int main() {
  try {
    SqliteTestDatabase fixture;
    fixture.migrate("001_transactions.sql");
    fixture.migrate("002_transaction_owners.sql");
    fixture.execute(
        "CREATE TABLE finance_category_owners(category_id INTEGER PRIMARY "
        "KEY,username TEXT NOT NULL);INSERT INTO categories "
        "VALUES(4,'Groceries'),(5,'Housing'),(6,'Bob only');INSERT INTO "
        "finance_category_owners VALUES(4,'alice'),(5,'alice'),(6,'bob');");
    budgy::Database db(fixture.path());
    budgy::TransactionRepository alice(db, "alice"), bob(db, "bob");
    require(budgy::CategoryRepository(db, "alice").listAll().size() == 2);
    require(budgy::CategoryRepository(db, "bob").listAll().size() == 1);
    auto first = alice.add({"Metro", -6500, "2026-09-24", 4});
    auto second = bob.add({"Bob", 100, "2026-09-24", 6});
    require(alice.listAll().size() == 1 && bob.listAll().size() == 1);
    require(alice.listAll()[0].amountCents == -6500 &&
            alice.listAll()[0].categoryName == "Groceries");
    require(!alice.setCategory(second, 99999));
    require(alice.setCategory(first, 5));
    require(alice.listAll()[0].categoryName == "Housing");
    require(alice.setCategory(first, std::nullopt));
    require(!alice.listAll()[0].categoryId);
    bool rejected = false;
    try {
      alice.add({"Foreign category", -100, "2026-09-24", 6});
    } catch (const std::invalid_argument &) {
      rejected = true;
    }
    require(rejected);
    rejected = false;
    try {
      alice.add({"Bad date", -100, "2026-02-30", std::nullopt});
    } catch (const std::invalid_argument &) {
      rejected = true;
    }
    require(rejected);
    alice.add({"Newer", 100, "2026-10-01", std::nullopt});
    require(alice.listAll(1)[0].name == "Newer");
    require(alice.listAll(1, 1)[0].id == first);
    fixture.execute("ALTER TABLE transactions RENAME TO unavailable");
    rejected = false;
    try {
      alice.listAll();
    } catch (const budgy::DatabaseError &) {
      rejected = true;
    }
    require(rejected);
    std::cout << "Team repositories: ownership, categories, exact cents, "
                 "ordering and failures passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
