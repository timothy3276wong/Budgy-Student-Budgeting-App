#pragma once
#include "AuthStore.hpp"
#include "database/Transaction.hpp"
#include <crow/json.h>
#include <regex>
#include <set>

namespace budgy::finance {
using auth::checkSqlite;
using auth::Statement;
using auth::WriteTransaction;
// Additive tables keep the team's transaction/category schema intact.
struct CategorySetup {
  std::string month;
  std::int64_t limit, spent;
  std::string date;
};
class Store {
  std::unique_ptr<sqlite3, decltype(&sqlite3_close)> connection_{nullptr,
                                                                 sqlite3_close};
  sqlite3 *db() { return connection_.get(); }

public:
  explicit Store(const std::string &path) {
    sqlite3 *raw = nullptr;
    auto code =
        sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READWRITE, nullptr);
    connection_.reset(raw);
    checkSqlite(code);
    checkSqlite(sqlite3_busy_timeout(raw, 3000));
    checkSqlite(
        sqlite3_exec(raw, "PRAGMA foreign_keys=ON", nullptr, nullptr, nullptr));
  }
  void initialize() {
    WriteTransaction tx(db());
    checkSqlite(sqlite3_exec(
        db(),
        "CREATE TABLE IF NOT EXISTS finance_category_owners("
        "category_id INTEGER PRIMARY KEY REFERENCES categories(id),"
        "username TEXT NOT NULL REFERENCES auth_users(username));"
        "CREATE INDEX IF NOT EXISTS finance_category_user ON "
        "finance_category_owners(username);"
        "CREATE TABLE IF NOT EXISTS finance_budgets("
        "username TEXT NOT NULL REFERENCES auth_users(username),month TEXT NOT "
        "NULL,"
        "limit_cents INTEGER NOT NULL CHECK(limit_cents>=0),PRIMARY "
        "KEY(username,month));"
        "CREATE TABLE IF NOT EXISTS finance_category_limits("
        "category_id INTEGER NOT NULL REFERENCES "
        "finance_category_owners(category_id),month TEXT NOT NULL,"
        "limit_cents INTEGER NOT NULL CHECK(limit_cents>=0),PRIMARY "
        "KEY(category_id,month));",
        nullptr, nullptr, nullptr));
    tx.commit();
  }
  static void validateMonth(const std::string &month) {
    if (!std::regex_match(month, std::regex("[0-9]{4}-(0[1-9]|1[0-2])")) ||
        month.substr(0, 4) == "0000")
      throw auth::Error(400, "month must be YYYY-MM");
  }
  void requireCategory(const std::string &user, std::int64_t id) {
    Statement s(db(), "SELECT 1 FROM finance_category_owners WHERE username=? "
                      "AND category_id=?");
    s.bind(1, user);
    s.bind(2, id);
    if (!s.next())
      throw auth::Error(400, "Unknown category for this account");
  }
  crow::json::wvalue categories(const std::string &user) {
    Statement s(
        db(),
        "SELECT c.id,c.name FROM categories c JOIN finance_category_owners o "
        "ON o.category_id=c.id WHERE o.username=? ORDER BY c.id");
    s.bind(1, user);
    crow::json::wvalue::list out;
    while (s.next()) {
      crow::json::wvalue row;
      row["id"] = s.integer(0);
      row["name"] = s.text(1);
      out.push_back(std::move(row));
    }
    return crow::json::wvalue(std::move(out));
  }
  crow::json::wvalue
  createCategory(const std::string &user, const std::string &name,
                 std::optional<CategorySetup> setup = std::nullopt) {
    if (name.empty() || name.size() > 80 ||
        name.find_first_not_of(" \t\r\n") == std::string::npos ||
        name.find_first_of("\r\n\t<>") != std::string::npos ||
        name.find('\0') != std::string::npos || name == "Uncategorized")
      throw auth::Error(400, "Category must be 1-80 bytes of plain text");
    if (setup) {
      validateMonth(setup->month);
      if (setup->limit < 0 || setup->limit > 100000000000LL ||
          setup->spent < 0 || setup->spent > database::kMaxAmountCents ||
          setup->date.substr(0, 7) != setup->month)
        throw auth::Error(400, "Invalid initial category budget/spending");
      database::validateTransaction(
          {"Opening spending", std::nullopt, setup->date, -setup->spent});
    }
    WriteTransaction tx(db());
    Statement duplicate(
        db(),
        "SELECT 1 FROM categories c JOIN finance_category_owners o ON "
        "c.id=o.category_id WHERE o.username=? AND c.name=? COLLATE NOCASE");
    duplicate.bind(1, user);
    duplicate.bind(2, name);
    if (duplicate.next())
      throw auth::Error(409, "Category already exists");
    Statement insert(db(), "INSERT INTO categories(name) VALUES(?)");
    insert.bind(1, name);
    insert.next();
    auto id = sqlite3_last_insert_rowid(db());
    Statement owner(db(), "INSERT INTO finance_category_owners VALUES(?,?)");
    owner.bind(1, id);
    owner.bind(2, user);
    owner.next();
    if (setup) {
      budget(user, setup->month, setup->limit, id);
      if (setup->spent > 0) {
        Statement opening(db(), "INSERT INTO "
                                "transactions(name,amount_cents,date,category_"
                                "id,user_id) VALUES(?,?,?,?,?)");
        opening.bind(1, "Opening spending: " + name);
        opening.bind(2, -setup->spent);
        opening.bind(3, setup->date);
        opening.bind(4, id);
        opening.bind(5, user);
        opening.next();
      }
    }
    tx.commit();
    crow::json::wvalue row;
    row["id"] = id;
    row["name"] = name;
    return row;
  }
  void budget(const std::string &user, const std::string &month,
              std::int64_t cents, std::optional<std::int64_t> category) {
    validateMonth(month);
    if (cents < 0 || cents > 100000000000LL)
      throw auth::Error(400, "Budget out of range");
    if (category)
      requireCategory(user, *category);
    Statement s(db(), category
                          ? "INSERT INTO finance_category_limits VALUES(?,?,?) "
                            "ON CONFLICT(category_id,month) DO UPDATE SET "
                            "limit_cents=excluded.limit_cents"
                          : "INSERT INTO finance_budgets VALUES(?,?,?) ON "
                            "CONFLICT(username,month) DO UPDATE SET "
                            "limit_cents=excluded.limit_cents");
    if (category)
      s.bind(1, *category);
    else
      s.bind(1, user);
    s.bind(2, month);
    s.bind(3, cents);
    s.next();
  }
  void
  budgets(const std::string &user, const std::string &month, std::int64_t total,
          const std::vector<std::pair<std::int64_t, std::int64_t>> &limits) {
    if (limits.size() > 100)
      throw auth::Error(400, "Too many category limits");
    std::set<std::int64_t> seen;
    for (const auto &item : limits) {
      if (!seen.insert(item.first).second)
        throw auth::Error(400, "Duplicate category limit");
      requireCategory(user, item.first);
    }
    WriteTransaction tx(db());
    budget(user, month, total, std::nullopt);
    for (const auto &item : limits)
      budget(user, month, item.second, item.first);
    tx.commit();
  }
  crow::json::wvalue summary(const std::string &user,
                             const std::string &month) {
    validateMonth(month);
    // One read snapshot for totals, categories and recent rows.
    checkSqlite(sqlite3_exec(db(), "BEGIN", nullptr, nullptr, nullptr));
    crow::json::wvalue out;
    out["month"] = month;
    Statement totals(db(), "SELECT COALESCE(SUM(amount_cents),0),"
                           "COALESCE(SUM(CASE WHEN substr(date,1,7)=? AND "
                           "amount_cents>0 THEN amount_cents ELSE 0 END),0),"
                           "COALESCE(SUM(CASE WHEN substr(date,1,7)=? AND "
                           "amount_cents<0 THEN -amount_cents ELSE 0 END),0) "
                           "FROM transactions WHERE user_id=?");
    totals.bind(1, month);
    totals.bind(2, month);
    totals.bind(3, user);
    totals.next();
    out["recorded_balance_cents"] = totals.integer(0);
    out["income_cents"] = totals.integer(1);
    out["spent_cents"] = totals.integer(2);
    Statement limit(
        db(),
        "SELECT limit_cents FROM finance_budgets WHERE username=? AND month=?");
    limit.bind(1, user);
    limit.bind(2, month);
    const bool configured = limit.next();
    out["budget_configured"] = configured;
    out["budget_cents"] = configured ? limit.integer(0) : 0;
    Statement categories(
        db(), "SELECT c.id,c.name,COALESCE(l.limit_cents,0),"
              "COALESCE((SELECT SUM(-t.amount_cents) FROM transactions t WHERE "
              "t.user_id=? AND t.category_id=c.id AND substr(t.date,1,7)=? AND "
              "t.amount_cents<0),0) "
              "FROM categories c JOIN finance_category_owners o ON "
              "o.category_id=c.id "
              "LEFT JOIN finance_category_limits l ON l.category_id=c.id AND "
              "l.month=? WHERE o.username=? ORDER BY c.id");
    categories.bind(1, user);
    categories.bind(2, month);
    categories.bind(3, month);
    categories.bind(4, user);
    crow::json::wvalue::list rows;
    while (categories.next()) {
      crow::json::wvalue row;
      row["id"] = categories.integer(0);
      row["name"] = categories.text(1);
      row["limit_cents"] = categories.integer(2);
      row["spent_cents"] = categories.integer(3);
      rows.push_back(std::move(row));
    }
    Statement uncategorized(
        db(), "SELECT COALESCE(SUM(-amount_cents),0) FROM transactions WHERE "
              "user_id=? AND substr(date,1,7)=? AND category_id IS NULL AND "
              "amount_cents<0");
    uncategorized.bind(1, user);
    uncategorized.bind(2, month);
    uncategorized.next();
    out["uncategorized_cents"] = uncategorized.integer(0);
    out["categories"] = std::move(rows);
    Statement recent(
        db(),
        "SELECT "
        "t.id,t.name,t.date,t.amount_cents,COALESCE(c.name,'Uncategorized') "
        "FROM transactions t LEFT JOIN categories c ON c.id=t.category_id "
        "WHERE t.user_id=? ORDER BY t.date DESC,t.id DESC LIMIT 5");
    recent.bind(1, user);
    crow::json::wvalue::list transactions;
    while (recent.next()) {
      crow::json::wvalue row;
      row["id"] = recent.integer(0);
      row["name"] = recent.text(1);
      row["date"] = recent.text(2);
      row["amount_cents"] = recent.integer(3);
      row["category"] = recent.text(4);
      transactions.push_back(std::move(row));
    }
    out["recent_transactions"] = std::move(transactions);
    return out;
  }
  // Budget Wrapped: one month's expenses plus the limits they are judged
  // against. Expenses are stored negative; they are returned positive.
  crow::json::wvalue wrapped(const std::string &user,
                             const std::string &month) {
    validateMonth(month);
    // One read snapshot so the budget, limits and rows agree.
    checkSqlite(sqlite3_exec(db(), "BEGIN", nullptr, nullptr, nullptr));
    crow::json::wvalue out;
    out["year"] = std::stoi(month.substr(0, 4));
    out["month"] = std::stoi(month.substr(5, 2));
    Statement budget(
        db(),
        "SELECT limit_cents FROM finance_budgets WHERE username=? AND month=?");
    budget.bind(1, user);
    budget.bind(2, month);
    out["monthly_budget_cents"] = budget.next() ? budget.integer(0) : 0;
    Statement categories(
        db(), "SELECT c.name,COALESCE(l.limit_cents,0) FROM categories c "
              "JOIN finance_category_owners o ON o.category_id=c.id "
              "LEFT JOIN finance_category_limits l ON l.category_id=c.id AND "
              "l.month=? WHERE o.username=? ORDER BY c.id");
    categories.bind(1, month);
    categories.bind(2, user);
    crow::json::wvalue::list categoryRows;
    while (categories.next()) {
      crow::json::wvalue row;
      row["name"] = categories.text(0);
      row["limit_cents"] = categories.integer(1);
      categoryRows.push_back(std::move(row));
    }
    out["categories"] = std::move(categoryRows);
    Statement expenses(
        db(), "SELECT t.name,COALESCE(c.name,'Uncategorized'),-t.amount_cents,"
              "t.date FROM transactions t LEFT JOIN categories c ON "
              "c.id=t.category_id WHERE t.user_id=? AND substr(t.date,1,7)=? "
              "AND t.amount_cents<0 ORDER BY t.date,t.id");
    expenses.bind(1, user);
    expenses.bind(2, month);
    crow::json::wvalue::list transactionRows;
    while (expenses.next()) {
      crow::json::wvalue row;
      row["merchant"] = expenses.text(0);
      row["category"] = expenses.text(1);
      row["amount_cents"] = expenses.integer(2);
      row["date"] = expenses.text(3);
      transactionRows.push_back(std::move(row));
    }
    out["transactions"] = std::move(transactionRows);
    checkSqlite(sqlite3_exec(db(), "COMMIT", nullptr, nullptr, nullptr));
    return out;
  }
  // Budget Wrapped: the month's budgets plus every transaction dated in it.
  static constexpr int kWrappedRowLimit = 10000;
  crow::json::wvalue wrappedDetails(const std::string &user,
                             const std::string &month) {
    validateMonth(month);
    checkSqlite(sqlite3_exec(db(), "BEGIN", nullptr, nullptr, nullptr));
    crow::json::wvalue out;
    out["month"] = month;
    Statement limit(
        db(),
        "SELECT limit_cents FROM finance_budgets WHERE username=? AND month=?");
    limit.bind(1, user);
    limit.bind(2, month);
    const bool configured = limit.next();
    out["budget_configured"] = configured;
    out["budget_cents"] = configured ? limit.integer(0) : 0;
    Statement categories(
        db(), "SELECT c.id,c.name,COALESCE(l.limit_cents,0) "
              "FROM categories c JOIN finance_category_owners o ON "
              "o.category_id=c.id "
              "LEFT JOIN finance_category_limits l ON l.category_id=c.id AND "
              "l.month=? WHERE o.username=? ORDER BY c.id");
    categories.bind(1, month);
    categories.bind(2, user);
    crow::json::wvalue::list categoryRows;
    while (categories.next()) {
      crow::json::wvalue row;
      row["id"] = categories.integer(0);
      row["name"] = categories.text(1);
      row["limit_cents"] = categories.integer(2);
      categoryRows.push_back(std::move(row));
    }
    out["categories"] = std::move(categoryRows);
    // ISO dates compare as text, so this range stays on the user/date index.
    Statement rows(
        db(), "SELECT t.id,t.name,t.date,t.amount_cents,t.category_id,"
              "COALESCE(c.name,'Uncategorized') "
              "FROM transactions t LEFT JOIN categories c ON c.id=t.category_id "
              "WHERE t.user_id=? AND t.date>=? AND t.date<=? "
              "ORDER BY t.date,t.id LIMIT ?");
    rows.bind(1, user);
    rows.bind(2, month + "-01");
    rows.bind(3, month + "-31");
    rows.bind(4, static_cast<std::int64_t>(kWrappedRowLimit + 1));
    crow::json::wvalue::list transactions;
    bool truncated = false;
    while (rows.next()) {
      if (static_cast<int>(transactions.size()) == kWrappedRowLimit) {
        truncated = true;
        break;
      }
      crow::json::wvalue row;
      row["id"] = rows.integer(0);
      row["name"] = rows.text(1);
      row["date"] = rows.text(2);
      row["amount_cents"] = rows.integer(3);
      if (rows.isNull(4))
        row["category_id"] = nullptr;
      else
        row["category_id"] = rows.integer(4);
      row["category"] = rows.text(5);
      transactions.push_back(std::move(row));
    }
    out["transactions"] = std::move(transactions);
    out["truncated"] = truncated;
    checkSqlite(sqlite3_exec(db(), "COMMIT", nullptr, nullptr, nullptr));
    return out;
  }
};
} // namespace budgy::finance
