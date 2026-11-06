#pragma once

#include "crow.h"
#include "budgy/TransactionRepository.h"

namespace budgy {

// GET /transactions, POST /transactions, PATCH /transactions/<id>
// `repo` must outlive `app`.
void registerTransactionRoutes(crow::SimpleApp& app, TransactionRepository& repo);

} // namespace budgy
