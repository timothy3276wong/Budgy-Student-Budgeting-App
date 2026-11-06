#include "budgy/TransactionRoutes.h"

namespace budgy {

namespace {

// True if v is a whole number (rejects 42.5 and "4250")
bool isInteger(const crow::json::rvalue& v) {
    return v.t() == crow::json::type::Number &&
           v.nt() != crow::json::num_type::Floating_point &&
           v.nt() != crow::json::num_type::Double_precision_floating_point;
}

crow::json::wvalue toJson(const Transaction& t) {
    crow::json::wvalue row;
    row["id"]           = t.id;
    row["name"]         = t.name;
    row["amount_cents"] = t.amountCents;
    row["date"]         = t.date;
    if (t.categoryId) {
        row["category_id"] = *t.categoryId;
        row["category"]    = t.categoryName;
    } else {
        row["category_id"] = nullptr;
        row["category"]    = "Uncategorized";
    }
    return row;
}

} // namespace

void registerTransactionRoutes(crow::SimpleApp& app, TransactionRepository& repo) {

    // GET /transactions: newest first, with the category id and name joined in
    CROW_ROUTE(app, "/transactions").methods(crow::HTTPMethod::GET)
    ([&repo] {
        try {
            crow::json::wvalue::list out;
            for (const Transaction& t : repo.listAll())
                out.push_back(toJson(t));
            return crow::response(crow::json::wvalue(out));
        } catch (const DatabaseError& e) {
            return crow::response(500, e.what());
        }
    });

    // POST /transactions  body: {"name":"Metro","amount_cents":-4250,"date":"2026-10-01","category_id":4}
    // amount_cents: negative = expense, positive = income
    CROW_ROUTE(app, "/transactions").methods(crow::HTTPMethod::POST)
    ([&repo](const crow::request& req) {
        auto body = crow::json::load(req.body);
        if (!body || !body.has("name") || !body.has("amount_cents") || !body.has("date"))
            return crow::response(400, "need name, amount_cents, date");
        if (body["name"].t() != crow::json::type::String ||
            body["date"].t() != crow::json::type::String)
            return crow::response(400, "name and date must be strings");
        if (!isInteger(body["amount_cents"]))
            return crow::response(400, "amount_cents must be a whole number of cents");
        bool hasCategory = body.has("category_id") && body["category_id"].t() != crow::json::type::Null;
        if (hasCategory && !isInteger(body["category_id"]))
            return crow::response(400, "category_id must be an integer");

        NewTransaction tx;
        tx.name        = body["name"].s();
        tx.amountCents = body["amount_cents"].i();
        tx.date        = body["date"].s();
        if (hasCategory) tx.categoryId = body["category_id"].i();   // category is optional

        try {
            crow::json::wvalue res;
            res["id"] = repo.add(tx);
            crow::response r(res);
            r.code = 201;
            return r;
        } catch (const QueryError& e) {
            return crow::response(400, e.what());   // e.g. category_id doesn't exist
        } catch (const DatabaseError& e) {
            return crow::response(500, e.what());
        }
    });

    // PATCH /transactions/<id>  body: {"category_id": 4}  (or null to clear it)
    CROW_ROUTE(app, "/transactions/<int>").methods(crow::HTTPMethod::PATCH)
    ([&repo](const crow::request& req, int id) {
        auto body = crow::json::load(req.body);
        if (!body || !body.has("category_id"))
            return crow::response(400, "need category_id");
        bool clear = body["category_id"].t() == crow::json::type::Null;
        if (!clear && !isInteger(body["category_id"]))
            return crow::response(400, "category_id must be an integer or null");

        std::optional<int64_t> categoryId;
        if (!clear) categoryId = body["category_id"].i();

        try {
            if (!repo.setCategory(id, categoryId))
                return crow::response(404, "no transaction with that id");
        } catch (const QueryError& e) {
            return crow::response(400, e.what());   // e.g. category_id doesn't exist
        } catch (const DatabaseError& e) {
            return crow::response(500, e.what());
        }

        crow::json::wvalue res;
        res["id"] = id;
        return crow::response(res);
    });
}

} // namespace budgy
