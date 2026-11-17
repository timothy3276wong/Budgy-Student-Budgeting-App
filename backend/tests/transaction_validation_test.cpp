#include "database/Transaction.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

using namespace budgy::database;

namespace {
int checks = 0;

template <typename Action>
void rejects(Action action) {
    ++checks;
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Expected invalid_argument");
}
}

int main() {
    try {
        TransactionInput valid{"Metro", 1, "2026-10-10", -4835};
        for (auto amount : {std::int64_t{0}, std::int64_t{1}, std::int64_t{-1},
                            kMaxAmountCents, -kMaxAmountCents}) {
            auto input = valid;
            input.amountCents = amount;
            validateTransaction(input);
            ++checks;
        }
        for (const auto* date : {"2000-02-29", "2024-02-29", "0001-01-01", "9999-12-31"}) {
            auto input = valid;
            input.date = date;
            validateTransaction(input);
            ++checks;
        }
        for (const auto* date : {"", "2026-2-01", "2026-02-29", "1900-02-29",
                                 "2026-04-31", "0000-01-01", "2026-00-01",
                                 "2026-13-01", "2026-01-00", "xxxx-10-10",
                                 "2026-10-10 trailing", "2026/10/10"}) {
            auto input = valid;
            input.date = date;
            rejects([&] { validateTransaction(input); });
        }
        for (auto amount : {kMaxAmountCents + 1, -kMaxAmountCents - 1,
                            std::numeric_limits<std::int64_t>::min(),
                            std::numeric_limits<std::int64_t>::max()}) {
            auto input = valid;
            input.amountCents = amount;
            rejects([&] { validateTransaction(input); });
        }
        for (const auto& text : {std::string{}, std::string{" \t\n"}, std::string{"a\0b", 3}}) {
            auto input = valid;
            input.name = text;
            rejects([&] { validateTransaction(input); });
            rejects([&] { validateUserId(text); });
        }
        auto input = valid;
        input.name = std::string(200, 'n');
        input.categoryId = std::nullopt;
        validateTransaction(input);
        ++checks;
        input.name += 'n';
        rejects([&] { validateTransaction(input); });
        input.name = "valid";
        input.categoryId = 0;
        rejects([&] { validateTransaction(input); });
        input.categoryId = -1;
        rejects([&] { validateTransaction(input); });
        validateUserId(std::string(128, 'u'));
        ++checks;
        rejects([] { validateUserId(std::string(129, 'u')); });
        validateTransaction({"McDonald's; DROP TABLE x; --", 1, "2026-10-10", -1});
        ++checks;
        std::cout << checks << " validation checks passed\n";
    } catch (const std::exception& error) {
        std::cerr << "Validation failed at check " << checks << ": " << error.what() << '\n';
        return 1;
    }
}
