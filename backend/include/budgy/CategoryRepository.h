#pragma once

#include "budgy/Database.h"
#include "budgy/Models.h"
#include <vector>

namespace budgy {

// All SQL for the categories table.
class CategoryRepository {
public:
    explicit CategoryRepository(Database& db) : db_(db) {}

    std::vector<Category> listAll();   // ordered by id

private:
    Database& db_;
};

} // namespace budgy
