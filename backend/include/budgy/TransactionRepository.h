#pragma once
#include "budgy/Database.h"
#include "budgy/Models.h"
#include <vector>
namespace budgy {
class TransactionRepository {
public:
  // Authentication supplies the owner; there is intentionally no unscoped
  // constructor.
  TransactionRepository(Database &db, std::string owner);
  std::vector<Transaction> listAll(int limit = 100, int offset = 0);
  int64_t add(const NewTransaction &tx);
  bool setCategory(int64_t id, std::optional<int64_t> categoryId);

private:
  void checkCategory(std::optional<int64_t> categoryId);
  Database &db_;
  std::string owner_;
};
} // namespace budgy
