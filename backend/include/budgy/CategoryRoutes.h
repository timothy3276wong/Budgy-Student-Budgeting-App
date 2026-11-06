#pragma once

#include "crow.h"
#include "budgy/CategoryRepository.h"

namespace budgy {

// GET /categories
// `repo` must outlive `app`.
void registerCategoryRoutes(crow::SimpleApp& app, CategoryRepository& repo);

} // namespace budgy
