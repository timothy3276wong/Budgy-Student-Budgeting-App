#include "database/TransactionRepository.hpp"
#include "SqliteStatement.hpp"
namespace budgy::database {
namespace {
using detail::Statement;
constexpr const char* selectColumns =
    "SELECT t.id, t.name, t.category_id, t.date, t.amount_cents, "
    "COALESCE(c.name, 'Uncategorized') FROM transactions t "
    "LEFT JOIN categories c ON c.id = t.category_id ";
Transaction readTransaction(const Statement& row) {
    std::optional<std::int64_t> categoryId;
    if (!row.isNull(2)) categoryId = row.integer(2);
    return {row.integer(0), {row.text(1), categoryId, row.text(3), row.integer(4)}, row.text(5)};
}
void validateIdentity(const std::string& userId, std::int64_t id) {
    validateUserId(userId);
    if (id <= 0) throw std::invalid_argument("Transaction ID must be positive");
}
void bindInput(Statement& query, const TransactionInput& input) {
    query.bind(1, input.name);
    query.bind(2, input.amountCents);
    query.bind(3, input.date);
    if (input.categoryId) query.bind(4, *input.categoryId);
    else query.bindNull(4);
}
}
TransactionRepository::TransactionRepository(SqliteConnection& connection)
    : connection_(connection) {}
Transaction TransactionRepository::create(const std::string& userId,
                                           const TransactionInput& input) {
    validateUserId(userId);
    validateTransaction(input);
    auto* database = connection_.nativeConnection();
    detail::WriteTransaction transaction(database);
    Statement insert(database,
        "INSERT INTO transactions (name, amount_cents, date, category_id, user_id) "
        "VALUES (?, ?, ?, ?, ?)");
    bindInput(insert, input);
    insert.bind(5, userId);
    insert.next();
    auto saved = find(userId, sqlite3_last_insert_rowid(database));
    if (!saved) throw std::runtime_error("Inserted transaction missing");
    transaction.commit();
    return *saved;
}
std::optional<Transaction> TransactionRepository::find(const std::string& userId,
                                                       std::int64_t id) {
    validateIdentity(userId, id);
    const std::string sql = std::string(selectColumns) + "WHERE t.user_id = ? AND t.id = ?";
    Statement query(connection_.nativeConnection(), sql.c_str());
    query.bind(1, userId);
    query.bind(2, id);
    if (!query.next()) return std::nullopt;
    return readTransaction(query);
}
std::vector<Transaction> TransactionRepository::list(const std::string& userId,
                                                     int limit, int offset) {
    validateUserId(userId);
    if (limit < 1 || limit > 100 || offset < 0)
        throw std::invalid_argument("List requires limit 1-100 and a nonnegative offset");
    const std::string sql = std::string(selectColumns) +
        "WHERE t.user_id = ? ORDER BY t.date DESC, t.id DESC LIMIT ? OFFSET ?";
    Statement query(connection_.nativeConnection(), sql.c_str());
    query.bind(1, userId);
    query.bind(2, static_cast<std::int64_t>(limit));
    query.bind(3, static_cast<std::int64_t>(offset));
    std::vector<Transaction> transactions;
    while (query.next()) transactions.push_back(readTransaction(query));
    return transactions;
}
std::optional<Transaction> TransactionRepository::update(
    const std::string& userId, std::int64_t id, const TransactionInput& input) {
    validateIdentity(userId, id);
    validateTransaction(input);
    auto* database = connection_.nativeConnection();
    detail::WriteTransaction transaction(database);
    Statement update(database,
        "UPDATE transactions SET name = ?, amount_cents = ?, date = ?, category_id = ? "
        "WHERE user_id = ? AND id = ?");
    bindInput(update, input);
    update.bind(5, userId);
    update.bind(6, id);
    update.next();
    auto saved = find(userId, id);
    transaction.commit();
    return saved;
}
bool TransactionRepository::remove(const std::string& userId, std::int64_t id) {
    validateIdentity(userId, id);
    auto* database = connection_.nativeConnection();
    Statement remove(database, "DELETE FROM transactions WHERE user_id = ? AND id = ?");
    remove.bind(1, userId);
    remove.bind(2, id);
    remove.next();
    return sqlite3_changes(database) == 1;
}
}
