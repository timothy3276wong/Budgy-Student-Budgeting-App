#include "crow.h"
#include "budgy/Database.h"
#include "budgy/CategoryRepository.h"
#include "budgy/TransactionRepository.h"
#include "budgy/CategoryRoutes.h"
#include "budgy/TransactionRoutes.h"
#include <iostream>
#include <memory>

// Wires the layers together:  Routes (HTTP/JSON) -> Repositories (SQL) -> Database
// To add a feature: write a FooRepository + FooRoutes, then register it below.
int main() {
    std::unique_ptr<budgy::Database> db;
    try {
        db = std::make_unique<budgy::Database>("budgy.db");
    } catch (const budgy::DatabaseError& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }

    budgy::CategoryRepository    categories(*db);
    budgy::TransactionRepository transactions(*db);

    crow::SimpleApp app;
    budgy::registerCategoryRoutes(app, categories);
    budgy::registerTransactionRoutes(app, transactions);

    app.port(18080).multithreaded().run();
}
