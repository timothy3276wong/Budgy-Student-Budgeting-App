// Adapted from main c2915fed (transactions-db): explicit authenticated owner,
// validation and checked SQLite results added for the shared server.
#include "budgy/TransactionRepository.h"
#include "database/Transaction.hpp"
namespace budgy {
namespace {
void checked(int result) {
  if (result != SQLITE_OK)
    throw DatabaseError("Cannot bind database input");
}
void text(sqlite3_stmt *s, int i, const std::string &v) {
  checked(sqlite3_bind_text(s, i, v.data(), static_cast<int>(v.size()),
                            SQLITE_TRANSIENT));
}
std::string columnText(sqlite3_stmt *s, int c) {
  const auto *p = sqlite3_column_text(s, c);
  return p ? std::string(reinterpret_cast<const char *>(p),
                         sqlite3_column_bytes(s, c))
           : std::string();
}
} // namespace
TransactionRepository::TransactionRepository(Database &db, std::string owner)
    : db_(db), owner_(std::move(owner)) {
  database::validateUserId(owner_);
}
void TransactionRepository::checkCategory(std::optional<int64_t> id) {
  if (!id)
    return;
  auto s = db_.prepare("SELECT 1 FROM finance_category_owners WHERE "
                       "category_id=? AND username=?");
  checked(sqlite3_bind_int64(s.get(), 1, *id));
  text(s.get(), 2, owner_);
  const auto rc = sqlite3_step(s.get());
  if (rc == SQLITE_DONE)
    throw std::invalid_argument("Unknown category for this account");
  if (rc != SQLITE_ROW)
    throw DatabaseError("Cannot read category ownership");
}
std::vector<Transaction> TransactionRepository::listAll(int limit, int offset) {
  if (limit < 1 || limit > 100 || offset < 0)
    throw std::invalid_argument("Invalid page");
  std::lock_guard<std::mutex> lock(db_.mutex());
  auto s = db_.prepare(
      "SELECT t.id,t.name,t.amount_cents,t.date,t.category_id,c.name FROM "
      "transactions t LEFT JOIN categories c ON t.category_id=c.id WHERE "
      "t.user_id=? ORDER BY t.date DESC,t.id DESC LIMIT ? OFFSET ?");
  text(s.get(), 1, owner_);
  checked(sqlite3_bind_int(s.get(), 2, limit));
  checked(sqlite3_bind_int(s.get(), 3, offset));
  std::vector<Transaction> rows;
  int rc;
  while ((rc = sqlite3_step(s.get())) == SQLITE_ROW) {
    Transaction t;
    t.id = sqlite3_column_int64(s.get(), 0);
    t.name = columnText(s.get(), 1);
    t.amountCents = sqlite3_column_int64(s.get(), 2);
    t.date = columnText(s.get(), 3);
    if (sqlite3_column_type(s.get(), 4) != SQLITE_NULL) {
      t.categoryId = sqlite3_column_int64(s.get(), 4);
      t.categoryName = columnText(s.get(), 5);
    }
    rows.push_back(std::move(t));
  }
  if (rc != SQLITE_DONE)
    throw DatabaseError("Cannot read transactions");
  return rows;
}
int64_t TransactionRepository::add(const NewTransaction &tx) {
  database::validateTransaction(
      {tx.name, tx.categoryId, tx.date, tx.amountCents});
  std::lock_guard<std::mutex> lock(db_.mutex());
  checkCategory(tx.categoryId);
  auto s = db_.prepare(
      "INSERT INTO transactions(name,amount_cents,date,category_id,user_id) "
      "VALUES(?,?,?,?,?)");
  text(s.get(), 1, tx.name);
  checked(sqlite3_bind_int64(s.get(), 2, tx.amountCents));
  text(s.get(), 3, tx.date);
  checked(tx.categoryId ? sqlite3_bind_int64(s.get(), 4, *tx.categoryId)
                        : sqlite3_bind_null(s.get(), 4));
  text(s.get(), 5, owner_);
  if (sqlite3_step(s.get()) != SQLITE_DONE)
    throw QueryError("Cannot save transaction");
  return db_.lastInsertId();
}
bool TransactionRepository::setCategory(int64_t id,
                                        std::optional<int64_t> categoryId) {
  if (id <= 0)
    throw std::invalid_argument("Invalid transaction ID");
  std::lock_guard<std::mutex> lock(db_.mutex());
  // Check row ownership first, so another user's ID is always indistinguishable
  // from missing.
  auto existing =
      db_.prepare("SELECT 1 FROM transactions WHERE user_id=? AND id=?");
  text(existing.get(), 1, owner_);
  checked(sqlite3_bind_int64(existing.get(), 2, id));
  const auto rc = sqlite3_step(existing.get());
  if (rc == SQLITE_DONE)
    return false;
  if (rc != SQLITE_ROW)
    throw DatabaseError("Cannot read transaction");
  checkCategory(categoryId);
  auto s = db_.prepare(
      "UPDATE transactions SET category_id=? WHERE id=? AND user_id=?");
  checked(categoryId ? sqlite3_bind_int64(s.get(), 1, *categoryId)
                     : sqlite3_bind_null(s.get(), 1));
  checked(sqlite3_bind_int64(s.get(), 2, id));
  text(s.get(), 3, owner_);
  if (sqlite3_step(s.get()) != SQLITE_DONE)
    throw QueryError("Cannot update transaction");
  return db_.changes() > 0;
}
} // namespace budgy
