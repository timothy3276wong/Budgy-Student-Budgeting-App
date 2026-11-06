// Repository tests. Each test uses a fresh in-memory database (":memory:"),
// so no server, no HTTP and no budgy.db file are involved.
//
// Run: ctest --test-dir backend/build -C Debug --output-on-failure

#include "budgy/Database.h"
#include "budgy/CategoryRepository.h"
#include "budgy/TransactionRepository.h"
#include <iostream>

using namespace budgy;

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static void defaultCategoriesExist() {
    Database db(":memory:");
    CategoryRepository categories(db);
    auto list = categories.listAll();
    CHECK(list.size() == 5);
    CHECK(list[0].id == 1 && list[0].name == "Income");
    CHECK(list[3].id == 4 && list[3].name == "Groceries");
}

static void addAndList() {
    Database db(":memory:");
    TransactionRepository repo(db);

    int64_t id = repo.add({"Metro", -6500, "2026-09-24", 4});
    CHECK(id == 1);

    auto list = repo.listAll();
    CHECK(list.size() == 1);
    CHECK(list[0].name == "Metro");
    CHECK(list[0].amountCents == -6500);
    CHECK(list[0].categoryId == 4);
    CHECK(list[0].categoryName == "Groceries");
}

static void categoryIsOptional() {
    Database db(":memory:");
    TransactionRepository repo(db);
    repo.add({"Old import", -1999, "2026-09-30", std::nullopt});

    auto list = repo.listAll();
    CHECK(list.size() == 1);
    CHECK(!list[0].categoryId.has_value());
    CHECK(list[0].categoryName.empty());
}

static void unknownCategoryIsRejected() {
    Database db(":memory:");
    TransactionRepository repo(db);
    bool threw = false;
    try {
        repo.add({"x", 100, "2026-09-01", 99});
    } catch (const QueryError&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(repo.listAll().empty());
}

static void newestFirst() {
    Database db(":memory:");
    TransactionRepository repo(db);
    repo.add({"older",       100, "2026-09-01", std::nullopt});
    repo.add({"newer",       100, "2026-09-10", std::nullopt});
    repo.add({"same day, 2", 100, "2026-09-10", std::nullopt});

    auto list = repo.listAll();
    CHECK(list.size() == 3);
    CHECK(list[0].name == "same day, 2");   // same date: newest added first
    CHECK(list[1].name == "newer");
    CHECK(list[2].name == "older");
}

static void setCategory() {
    Database db(":memory:");
    TransactionRepository repo(db);
    int64_t id = repo.add({"Metro", -6500, "2026-09-24", std::nullopt});

    CHECK(repo.setCategory(id, 5));
    CHECK(repo.listAll()[0].categoryName == "Housing");

    CHECK(repo.setCategory(id, std::nullopt));          // clear it
    CHECK(!repo.listAll()[0].categoryId.has_value());

    CHECK(!repo.setCategory(999, 1));                   // no such transaction

    bool threw = false;
    try { repo.setCategory(id, 99); } catch (const QueryError&) { threw = true; }
    CHECK(threw);                                       // no such category
}

int main() {
    defaultCategoriesExist();
    addAndList();
    categoryIsOptional();
    unknownCategoryIsRejected();
    newestFirst();
    setCategory();

    if (failures == 0) std::cout << "All repository tests passed\n";
    return failures == 0 ? 0 : 1;
}
