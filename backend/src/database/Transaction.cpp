#include "database/Transaction.hpp"

#include <stdexcept>

namespace budgy::database {
namespace {

void validateText(const std::string& value, std::size_t maximum, const char* message) {
    const bool blank = value.find_first_not_of(" \t\r\n\f\v") == std::string::npos;
    if (blank || value.size() > maximum || value.find('\0') != std::string::npos) {
        throw std::invalid_argument(message);
    }
}

bool isCalendarDate(const std::string& date) {
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
        return false;
    }
    for (std::size_t position = 0; position < date.size(); ++position) {
        if (position != 4 && position != 7 &&
            (date[position] < '0' || date[position] > '9')) {
            return false;
        }
    }
    const int year = std::stoi(date.substr(0, 4));
    const int month = std::stoi(date.substr(5, 2));
    const int day = std::stoi(date.substr(8, 2));
    if (year == 0 || month < 1 || month > 12 || day < 1) {
        return false;
    }
    const int monthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leapYear = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day <= monthDays[month - 1] + (month == 2 && leapYear ? 1 : 0);
}

}  // namespace

void validateUserId(const std::string& userId) {
    validateText(userId, 128, "User ID must contain 1–128 bytes of nonblank text");
}

void validateTransaction(const TransactionInput& transaction) {
    validateText(transaction.name, 200, "Transaction name must contain 1–200 bytes");
    if (transaction.categoryId && *transaction.categoryId <= 0) {
        throw std::invalid_argument("Category ID must be positive when provided");
    }
    if (!isCalendarDate(transaction.date)) {
        throw std::invalid_argument("Transaction date must be a valid YYYY-MM-DD date");
    }
    if (transaction.amountCents < -kMaxAmountCents ||
        transaction.amountCents > kMaxAmountCents) {
        throw std::invalid_argument("Transaction amount exceeds supported cents range");
    }
}

}  // namespace budgy::database
