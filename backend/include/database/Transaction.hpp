#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace budgy::database {

// Signed cents: income is positive, expenses negative. No floating-point money.
struct TransactionInput {
    std::string name;
    std::optional<std::int64_t> categoryId;
    std::string date;  // YYYY-MM-DD, an actual calendar date (years 0001–9999).
    std::int64_t amountCents;
};

struct Transaction {
    std::int64_t id;
    TransactionInput fields;
    std::string categoryName;
};

// Kept below JavaScript's safe-integer limit for lossless JSON integration.
constexpr std::int64_t kMaxAmountCents = 999999999999;

// Rejects blank, oversized, or NUL-containing text and invalid dates/amounts.
// Throws std::invalid_argument. Does not modify or silently trim the input.
void validateTransaction(const TransactionInput& transaction);
void validateUserId(const std::string& userId);

}  // namespace budgy::database
