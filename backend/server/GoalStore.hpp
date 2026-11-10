#pragma once
#include "../src/goals.h"
#include "FinanceStore.hpp"
#include "database/Transaction.hpp"
#include <cmath>
#include <cstring>
namespace budgy::goals {
using auth::checkSqlite;
using auth::Statement;
using auth::WriteTransaction;
class Store {
  std::string path_;
  std::unique_ptr<sqlite3, decltype(&sqlite3_close)> connection_{nullptr,
                                                                 sqlite3_close};
  sqlite3 *db() { return connection_.get(); }
  static constexpr const char *columns =
      "SELECT "
      "id,username,goal_type,target_cents,saved_cents,category_id,start_date,"
      "target_date FROM finance_goals ";
  Goal read(const Statement &row) {
    Goal goal{};
    goal.id = row.integer(0);
    goal.user_id = row.text(1);
    goal.Goal_Type = static_cast<int>(row.integer(2));
    goal.targ_amount = row.integer(3) / 100.0;
    goal.curr_amount = row.integer(4) / 100.0;
    goal.cat_id = row.isNull(5) ? -1 : row.integer(5);
    const auto start = row.text(6), end = row.text(7);
    std::memcpy(goal.start_date, start.c_str(), 11);
    std::memcpy(goal.targ_date, end.c_str(), 11);
    std::int64_t spent = 0;
    if (goal.Goal_Type != SAVE_AMOUNT) {
      Statement s(db(), "SELECT COALESCE(SUM(-amount_cents),0) FROM "
                        "transactions WHERE user_id=? AND date>=? AND date<=? "
                        "AND amount_cents<0 AND (? IS NULL OR category_id=?)");
      s.bind(1, goal.user_id);
      s.bind(2, start);
      s.bind(3, std::min(formatDate(getCurrDate()), end));
      if (goal.Goal_Type == CAT_LIM) {
        s.bind(4, goal.cat_id);
        s.bind(5, goal.cat_id);
      } else {
        s.bindNull(4);
        s.bindNull(5);
      }
      s.next();
      spent = s.integer(0);
    }
    refreshGoal(goal, spent / 100.0);
    return goal;
  }

public:
  explicit Store(const std::string &path) : path_(path) {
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
        "CREATE TABLE IF NOT EXISTS finance_goals("
        "id INTEGER PRIMARY KEY,username TEXT NOT NULL REFERENCES "
        "auth_users(username),"
        "goal_type INTEGER NOT NULL CHECK(goal_type IN (0,1,2)),target_cents "
        "INTEGER NOT NULL CHECK(target_cents>0),"
        "saved_cents INTEGER NOT NULL DEFAULT 0 "
        "CHECK(saved_cents>=0),category_id INTEGER REFERENCES categories(id),"
        "start_date TEXT NOT NULL CHECK(length(start_date)=10),target_date "
        "TEXT NOT NULL CHECK(length(target_date)=10),"
        "CHECK((goal_type=1 AND category_id IS NOT NULL) OR (goal_type!=1 AND "
        "category_id IS NULL)));"
        "CREATE INDEX IF NOT EXISTS finance_goals_owner ON "
        "finance_goals(username,id DESC);",
        nullptr, nullptr, nullptr));
    tx.commit();
  }
  std::vector<Goal> list(const std::string &owner, int limit = 100,
                         int offset = 0) {
    if (limit < 1 || limit > 100 || offset < 0)
      throw auth::Error(400, "Invalid page");
    checkSqlite(sqlite3_exec(db(), "BEGIN", nullptr, nullptr, nullptr));
    const auto sql = std::string(columns) +
                     "WHERE username=? ORDER BY id DESC LIMIT ? OFFSET ?";
    Statement s(db(), sql.c_str());
    s.bind(1, owner);
    s.bind(2, limit);
    s.bind(3, offset);
    std::vector<Goal> result;
    while (s.next())
      result.push_back(read(s));
    return result;
  }
  std::optional<Goal> find(const std::string &owner, std::int64_t id) {
    const auto sql = std::string(columns) + "WHERE username=? AND id=?";
    Statement s(db(), sql.c_str());
    s.bind(1, owner);
    s.bind(2, id);
    if (!s.next())
      return std::nullopt;
    return read(s);
  }
  Goal create(const std::string &owner, int type, std::int64_t target,
              std::optional<std::int64_t> category,
              const std::string &deadline) {
    if (target < 1 || target > database::kMaxAmountCents || type < 0 ||
        type > 2)
      throw auth::Error(400, "Invalid goal amount or type");
    if ((type == CAT_LIM) != category.has_value())
      throw auth::Error(400, "Category is required only for a category limit");
    if (category)
      finance::Store(path_).requireCategory(owner, *category);
    Goal value{};
    const auto code =
        createGoal(value, owner, static_cast<Goal_Type>(type), target / 100.0,
                   category.value_or(-1), deadline);
    if (code != GOAL_SET)
      throw auth::Error(400, goalErrorMessage(code));
    Goal savedGoal{};
    {
      WriteTransaction tx(db());
      Statement s(db(),
                  "INSERT INTO "
                  "finance_goals(username,goal_type,target_cents,category_id,"
                  "start_date,target_date) VALUES(?,?,?,?,?,?)");
      s.bind(1, owner);
      s.bind(2, type);
      s.bind(3, target);
      if (category)
        s.bind(4, *category);
      else
        s.bindNull(4);
      s.bind(5, std::string(value.start_date));
      s.bind(6, deadline);
      s.next();
      savedGoal = *find(owner, sqlite3_last_insert_rowid(db()));
      tx.commit();
    }
    return savedGoal;
  }
  std::optional<Goal> update(const std::string &owner, std::int64_t id,
                             std::int64_t target, const std::string &deadline,
                             std::optional<std::int64_t> saved) {
    const auto existing = find(owner, id);
    if (!existing)
      return std::nullopt;
    if (target < 1 || target > database::kMaxAmountCents ||
        (saved && (*saved < 0 || *saved > database::kMaxAmountCents)))
      throw auth::Error(400, "Invalid goal amount");
    if (saved && existing->Goal_Type != SAVE_AMOUNT)
      throw auth::Error(400, "Spending progress comes from transactions");
    Goal validation{};
    const auto code = createGoal(validation, owner,
                                 static_cast<Goal_Type>(existing->Goal_Type),
                                 target / 100.0, existing->cat_id, deadline);
    if (code != GOAL_SET)
      throw auth::Error(400, goalErrorMessage(code));
    Statement s(db(), "UPDATE finance_goals SET "
                      "target_cents=?,target_date=?,saved_cents=COALESCE(?,"
                      "saved_cents) WHERE username=? AND id=?");
    s.bind(1, target);
    s.bind(2, deadline);
    if (saved)
      s.bind(3, *saved);
    else
      s.bindNull(3);
    s.bind(4, owner);
    s.bind(5, id);
    s.next();
    return find(owner, id);
  }
  bool remove(const std::string &owner, std::int64_t id) {
    Statement s(db(), "DELETE FROM finance_goals WHERE username=? AND id=?");
    s.bind(1, owner);
    s.bind(2, id);
    s.next();
    return sqlite3_changes(db()) == 1;
  }
};
inline crow::json::wvalue serialize(const Goal &goal) {
  crow::json::wvalue out;
  out["id"] = goal.id;
  out["type"] = goal.Goal_Type;
  out["target_cents"] =
      static_cast<std::int64_t>(std::llround(goal.targ_amount * 100));
  out["current_cents"] =
      static_cast<std::int64_t>(std::llround(goal.curr_amount * 100));
  out["start_date"] = std::string(goal.start_date);
  out["target_date"] = std::string(goal.targ_date);
  if (goal.cat_id > 0)
    out["category_id"] = goal.cat_id;
  else
    out["category_id"] = nullptr;
  out["status"] = goal.Goal_Stat;
  out["progress"] = goalProgress(goal);
  return out;
}
} // namespace budgy::goals
