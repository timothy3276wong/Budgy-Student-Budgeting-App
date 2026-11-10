#pragma once
#include "budgy/Database.h"
#include "budgy/Models.h"
#include <vector>
namespace budgy {
class CategoryRepository {
public:
  CategoryRepository(Database &db, std::string owner);
  std::vector<Category> listAll();

private:
  Database &db_;
  std::string owner_;
};
} // namespace budgy
