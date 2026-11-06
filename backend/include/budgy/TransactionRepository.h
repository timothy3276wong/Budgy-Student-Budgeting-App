#pragma once

#include "budgy/Database.h"
#include "budgy/Models.h"
#include <optional>
#include <vector>

namespace budgy {

// All SQL for the transactions table.
class TransactionRepository {
public:
    explicit TransactionRepository(Database& db) : db_(db) {}

    // Newest date first; same date: newest added first. Category name joined in.
    std::vector<Transaction> listAll();

    // Returns the new id. Throws QueryError if SQLite rejects it
    // (e.g. categoryId doesn't exist).
    int64_t add(const NewTransaction& tx);

    // Empty categoryId clears the category. Returns false if there's no
    // transaction with that id. Throws QueryError if the category doesn't exist.
    bool setCategory(int64_t id, std::optional<int64_t> categoryId);

private:
    Database& db_;
};

} // namespace budgy
