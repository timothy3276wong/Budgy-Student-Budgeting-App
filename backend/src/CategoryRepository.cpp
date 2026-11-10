#include "budgy/CategoryRepository.h"
#include "database/Transaction.hpp"
namespace budgy {
CategoryRepository::CategoryRepository(Database &db, std::string owner)
    : db_(db), owner_(std::move(owner)) {
  database::validateUserId(owner_);
}
std::vector<Category> CategoryRepository::listAll() {
  std::lock_guard<std::mutex> lock(db_.mutex());
  auto s = db_.prepare(
      "SELECT c.id,c.name FROM categories c JOIN finance_category_owners o ON "
      "o.category_id=c.id WHERE o.username=? ORDER BY c.id");
  if (sqlite3_bind_text(s.get(), 1, owner_.data(),
                        static_cast<int>(owner_.size()),
                        SQLITE_TRANSIENT) != SQLITE_OK)
    throw DatabaseError("Cannot bind account");
  std::vector<Category> rows;
  int rc;
  while ((rc = sqlite3_step(s.get())) == SQLITE_ROW) {
    const auto *p = sqlite3_column_text(s.get(), 1);
    rows.push_back({sqlite3_column_int64(s.get(), 0),
                    p ? reinterpret_cast<const char *>(p) : ""});
  }
  if (rc != SQLITE_DONE)
    throw DatabaseError("Cannot read categories");
  return rows;
}
} // namespace budgy
