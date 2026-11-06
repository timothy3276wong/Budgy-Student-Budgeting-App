#include "budgy/CategoryRepository.h"

namespace budgy {

std::vector<Category> CategoryRepository::listAll() {
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement stmt = db_.prepare("SELECT id, name FROM categories ORDER BY id;");

    std::vector<Category> out;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Category c;
        c.id   = sqlite3_column_int64(stmt.get(), 0);
        c.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 1));
        out.push_back(std::move(c));
    }
    return out;
}

} // namespace budgy
