#include "crow.h"
#include <sqlite3.h>
#include <mutex>
#include <iostream>

sqlite3* db = nullptr;
std::mutex dbMutex;   // only one route touches the DB at a time

int main() {
    if (sqlite3_open("budgy.db", &db) != SQLITE_OK) {
        std::cerr << "Can't open DB: " << sqlite3_errmsg(db) << "\n";
        return 1;
    }

    sqlite3_exec(db, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);

    sqlite3_exec(db,
    "CREATE TABLE IF NOT EXISTS categories ("
    "  id INTEGER PRIMARY KEY, name TEXT NOT NULL);"
    "CREATE TABLE IF NOT EXISTS transactions ("
    "  id INTEGER PRIMARY KEY, name TEXT NOT NULL,"
    "  amount_cents INTEGER NOT NULL, date TEXT NOT NULL,"
    "  category_id INTEGER REFERENCES categories(id));",
    nullptr, nullptr, nullptr);

    crow::SimpleApp app;
    // POST /transactions  body: {"name":"Metro","amount_cents":4250,"date":"2026-10-01","category_id":1}
    CROW_ROUTE(app, "/transactions").methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        auto body = crow::json::load(req.body);
        if (!body || !body.has("name") || !body.has("amount_cents") || !body.has("date"))
            return crow::response(400, "need name, amount_cents, date");

        std::lock_guard<std::mutex> lock(dbMutex);
        sqlite3_stmt* stmt;
        sqlite3_prepare_v2(db,
            "INSERT INTO transactions (name, amount_cents, date, category_id) VALUES (?, ?, ?, ?);",
            -1, &stmt, nullptr);

        std::string name = body["name"].s();
        std::string date = body["date"].s();
        sqlite3_bind_text (stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, body["amount_cents"].i());
        sqlite3_bind_text (stmt, 3, date.c_str(), -1, SQLITE_TRANSIENT);
        if (body.has("category_id")) sqlite3_bind_int(stmt, 4, body["category_id"].i());
        else                         sqlite3_bind_null(stmt, 4);   // category is optional

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        if (rc != SQLITE_DONE)
            return crow::response(400, sqlite3_errmsg(db));   // e.g. category_id doesn't exist

        crow::json::wvalue res;
        res["id"] = (int64_t)sqlite3_last_insert_rowid(db);
        crow::response r(res);
        r.code = 201;
        return r;
    });

    // GET /transactions: newest first, with the category name joined in
    CROW_ROUTE(app, "/transactions").methods(crow::HTTPMethod::GET)
    ([] {
        std::lock_guard<std::mutex> lock(dbMutex);
        sqlite3_stmt* stmt;
        sqlite3_prepare_v2(db,
            "SELECT t.id, t.name, t.amount_cents, t.date, c.name "
            "FROM transactions t LEFT JOIN categories c ON t.category_id = c.id "
            "ORDER BY t.date DESC;",
            -1, &stmt, nullptr);

        crow::json::wvalue::list out;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            crow::json::wvalue row;
            row["id"]           = sqlite3_column_int(stmt, 0);
            row["name"]         = std::string((const char*)sqlite3_column_text(stmt, 1));
            row["amount_cents"] = (int64_t)sqlite3_column_int64(stmt, 2);
            row["date"]         = std::string((const char*)sqlite3_column_text(stmt, 3));
            auto cat = sqlite3_column_text(stmt, 4);   // NULL if the transaction has no category
            row["category"]     = cat ? std::string((const char*)cat) : "Uncategorized";
            out.push_back(std::move(row));
        }
        sqlite3_finalize(stmt);
        return crow::json::wvalue(out);
    });

    app.port(18080).multithreaded().run();
    sqlite3_close(db);
}