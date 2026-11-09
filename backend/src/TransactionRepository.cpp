#include "budgy/TransactionRepository.h"

namespace budgy {

namespace {
std::string columnText(sqlite3_stmt* stmt, int col) {
    const unsigned char* text = sqlite3_column_text(stmt, col);
    return text ? reinterpret_cast<const char*>(text) : "";
}
} // namespace

std::vector<Transaction> TransactionRepository::listAll() {
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement stmt = db_.prepare(
        "SELECT t.id, t.name, t.amount_cents, t.date, t.category_id, c.name "
        "FROM transactions t LEFT JOIN categories c ON t.category_id = c.id "
        "ORDER BY t.date DESC, t.id DESC;");

    std::vector<Transaction> out;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Transaction t;
        t.id          = sqlite3_column_int64(stmt.get(), 0);
        t.name        = columnText(stmt.get(), 1);
        t.amountCents = sqlite3_column_int64(stmt.get(), 2);
        t.date        = columnText(stmt.get(), 3);
        if (sqlite3_column_type(stmt.get(), 4) != SQLITE_NULL) {
            t.categoryId   = sqlite3_column_int64(stmt.get(), 4);
            t.categoryName = columnText(stmt.get(), 5);
        }
        out.push_back(std::move(t));
    }
    return out;
}

int64_t TransactionRepository::add(const NewTransaction& tx) {
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement stmt = db_.prepare(
        "INSERT INTO transactions (name, amount_cents, date, category_id) VALUES (?, ?, ?, ?);");

    sqlite3_bind_text (stmt.get(), 1, tx.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt.get(), 2, tx.amountCents);
    sqlite3_bind_text (stmt.get(), 3, tx.date.c_str(), -1, SQLITE_TRANSIENT);
    if (tx.categoryId) sqlite3_bind_int64(stmt.get(), 4, *tx.categoryId);
    else               sqlite3_bind_null (stmt.get(), 4);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE)
        throw QueryError(db_.lastError());
    return db_.lastInsertId();
}

bool TransactionRepository::setCategory(int64_t id, std::optional<int64_t> categoryId) {
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement stmt = db_.prepare("UPDATE transactions SET category_id = ? WHERE id = ?;");

    if (categoryId) sqlite3_bind_int64(stmt.get(), 1, *categoryId);
    else            sqlite3_bind_null (stmt.get(), 1);
    sqlite3_bind_int64(stmt.get(), 2, id);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE)
        throw QueryError(db_.lastError());
    return db_.changes() > 0;
}

} // namespace budgy
