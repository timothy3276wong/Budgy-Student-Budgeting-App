#include "budgy/CategoryRoutes.h"

namespace budgy {

void registerCategoryRoutes(crow::SimpleApp& app, CategoryRepository& repo) {
    // GET /categories -> [{"id":1,"name":"Income"}, ...]
    CROW_ROUTE(app, "/categories").methods(crow::HTTPMethod::GET)
    ([&repo] {
        try {
            crow::json::wvalue::list out;
            for (const Category& c : repo.listAll()) {
                crow::json::wvalue row;
                row["id"]   = c.id;
                row["name"] = c.name;
                out.push_back(std::move(row));
            }
            return crow::response(crow::json::wvalue(out));
        } catch (const DatabaseError& e) {
            return crow::response(500, e.what());
        }
    });
}

} // namespace budgy
