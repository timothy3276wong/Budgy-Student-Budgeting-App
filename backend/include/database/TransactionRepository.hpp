#pragma once

#include "database/SqliteConnection.hpp"
#include "database/Transaction.hpp"

#include <optional>
#include <vector>

namespace budgy::database {

// A request/worker owns its connection; do not share one concurrently or move
// it while this repository uses it. The connection must outlive the repository.
// userId MUST come from the authenticated server-side identity, not request JSON.
// Each operation is atomic; database failures propagate (never become empty data).
class TransactionRepository {
public:
    explicit TransactionRepository(SqliteConnection& connection);

    Transaction create(const std::string& userId, const TransactionInput& input);
    std::optional<Transaction> find(const std::string& userId, std::int64_t id);
    // Newest date first, then newest ID. Page size 1–100; offset >= 0.
    std::vector<Transaction> list(const std::string& userId, int limit = 50,
                                  int offset = 0);
    // Missing and other-user rows both yield nullopt/false, without disclosing ownership.
    std::optional<Transaction> update(const std::string& userId, std::int64_t id,
                                       const TransactionInput& input);
    bool remove(const std::string& userId, std::int64_t id);

private:
    SqliteConnection& connection_;
};

}  // namespace budgy::database
