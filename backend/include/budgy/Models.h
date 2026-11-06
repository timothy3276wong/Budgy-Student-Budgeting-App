#pragma once

#include <cstdint>
#include <optional>
#include <string>

// Plain data types shared by every layer. No SQL, no JSON.

namespace budgy {

struct Category {
    int64_t id = 0;
    std::string name;
};

struct Transaction {
    int64_t id = 0;
    std::string name;
    int64_t amountCents = 0;               // negative = expense, positive = income
    std::string date;                      // "YYYY-MM-DD"
    std::optional<int64_t> categoryId;     // empty = no category
    std::string categoryName;              // empty when categoryId is empty
};

// What a caller provides to create a transaction (the database assigns the id)
struct NewTransaction {
    std::string name;
    int64_t amountCents = 0;
    std::string date;
    std::optional<int64_t> categoryId;
};

} // namespace budgy
