#pragma once
#include "AuthStore.hpp"
#include "database/Transaction.hpp"
#include <crow.h>
#include <set>

namespace budgy::pages {
inline void fields(const crow::json::rvalue &v,
                   std::initializer_list<std::string> keys) {
  if (v.t() != crow::json::type::Object || v.size() != keys.size())
    throw auth::Error(400, "Invalid fields");
  for (const auto &key : keys)
    if (!v.has(key))
      throw auth::Error(400, "Missing field");
}
inline std::string text(const crow::json::rvalue &v, size_t max,
                        bool required = false) {
  if (v.t() != crow::json::type::String)
    throw auth::Error(400, "Expected text");
  std::string s = v.s();
  if (s.size() > max || s.find('\0') != std::string::npos ||
      (required && s.find_first_not_of(" \t\r\n") == std::string::npos))
    throw auth::Error(400, "Invalid text length");
  return s;
}
inline std::int64_t number(const crow::json::rvalue &v, std::int64_t low,
                           std::int64_t high) {
  if (v.t() != crow::json::type::Number ||
      v.nt() == crow::json::num_type::Floating_point || v.d() < low ||
      v.d() > high)
    throw auth::Error(400, "Invalid integer");
  return v.i();
}
inline void array(const crow::json::rvalue &v, size_t limit) {
  if (v.t() != crow::json::type::List || v.size() > limit)
    throw auth::Error(400, "Invalid list size");
}
inline void validateYears(const crow::json::rvalue &years) {
  array(years, 10);
  std::set<std::int64_t> seenYears;
  for (const auto &year : years) {
    fields(year, {"start_year", "semesters"});
    if (!seenYears.insert(number(year["start_year"], 1900, 2200)).second)
      throw auth::Error(400, "Duplicate year");
    array(year["semesters"], 4);
    std::set<std::string> seenTerms;
    for (const auto &term : year["semesters"]) {
      fields(term, {"name", "courses", "fees", "funding", "flat_tuition_cents",
                    "university_balance_cents"});
      if (!seenTerms.insert(text(term["name"], 80, true)).second)
        throw auth::Error(400, "Duplicate semester");
      number(term["flat_tuition_cents"], 0, database::kMaxAmountCents);
      number(term["university_balance_cents"], -database::kMaxAmountCents,
             database::kMaxAmountCents);
      array(term["courses"], 40);
      for (const auto &course : term["courses"]) {
        fields(course, {"code", "name", "credits_milli", "tuition_cents"});
        text(course["code"], 64);
        text(course["name"], 200);
        number(course["credits_milli"], 0, 1000000);
        number(course["tuition_cents"], 0, database::kMaxAmountCents);
      }
      for (const auto *name : {"fees", "funding"}) {
        array(term[name], 40);
        for (const auto &row : term[name]) {
          fields(row, {"name", "amount_cents"});
          text(row["name"], 200);
          number(row["amount_cents"], 0, database::kMaxAmountCents);
        }
      }
    }
  }
}
struct Debt {
  std::int64_t id;
  std::string friendName, note, date;
  std::int64_t cents;
};
inline crow::json::wvalue json(const Debt &row) {
  crow::json::wvalue out;
  out["id"] = row.id;
  out["friend"] = row.friendName;
  out["note"] = row.note;
  out["date"] = row.date;
  out["amount_cents"] = row.cents;
  return out;
}
class Store {
  std::unique_ptr<sqlite3, decltype(&sqlite3_close)> connection_{nullptr,
                                                                 sqlite3_close};
  sqlite3 *db() { return connection_.get(); }
  Debt read(auth::Statement &s) {
    return {s.integer(0), s.text(1), s.text(2), s.text(3), s.integer(4)};
  }

public:
  explicit Store(const std::string &path) {
    sqlite3 *raw = nullptr;
    auto code =
        sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READWRITE, nullptr);
    connection_.reset(raw);
    auth::checkSqlite(code);
    auth::checkSqlite(sqlite3_busy_timeout(raw, 3000));
    auth::checkSqlite(
        sqlite3_exec(raw, "PRAGMA foreign_keys=ON", nullptr, nullptr, nullptr));
  }
  void initialize() {
    auth::checkSqlite(sqlite3_exec(
        db(),
        "CREATE TABLE IF NOT EXISTS student_plans(username TEXT PRIMARY KEY "
        "REFERENCES auth_users(username),revision INTEGER NOT NULL "
        "CHECK(revision>0),years_json TEXT NOT NULL);"
        "CREATE TABLE IF NOT EXISTS friend_debts(id INTEGER PRIMARY KEY "
        "AUTOINCREMENT,username TEXT NOT NULL REFERENCES "
        "auth_users(username),friend TEXT NOT NULL,note TEXT NOT NULL,date "
        "TEXT NOT NULL,amount_cents INTEGER NOT NULL CHECK(amount_cents!=0));"
        "CREATE INDEX IF NOT EXISTS friend_debts_owner ON "
        "friend_debts(username,id DESC);",
        nullptr, nullptr, nullptr));
  }
  crow::json::wvalue plan(const std::string &owner) {
    auth::Statement s(
        db(), "SELECT revision,years_json FROM student_plans WHERE username=?");
    s.bind(1, owner);
    crow::json::wvalue out;
    out["revision"] = 0;
    out["years"] = crow::json::wvalue::list{};
    if (s.next()) {
      out["revision"] = s.integer(0);
      out["years"] = crow::json::wvalue(crow::json::load(s.text(1)));
    }
    return out;
  }
  crow::json::wvalue savePlan(const std::string &owner, std::int64_t revision,
                              const crow::json::rvalue &years) {
    validateYears(years);
    auth::WriteTransaction tx(db());
    auth::Statement current(
        db(), "SELECT revision FROM student_plans WHERE username=?");
    current.bind(1, owner);
    auto stored = current.next() ? current.integer(0) : 0;
    if (stored != revision)
      throw auth::Error(
          409, "Plan changed on another device. Reload before saving.");
    auth::Statement s(
        db(),
        "INSERT INTO student_plans VALUES(?,?,?) ON CONFLICT(username) DO "
        "UPDATE SET revision=excluded.revision,years_json=excluded.years_json");
    s.bind(1, owner);
    s.bind(2, revision + 1);
    s.bind(3, crow::json::wvalue(years).dump());
    s.next();
    auto out = plan(owner);
    tx.commit();
    return out;
  }
  std::vector<Debt> debts(const std::string &owner, int limit, int offset) {
    if (limit < 1 || limit > 100 || offset < 0)
      throw auth::Error(400, "Invalid page");
    auth::Statement s(
        db(), "SELECT id,friend,note,date,amount_cents FROM friend_debts WHERE "
              "username=? ORDER BY id DESC LIMIT ? OFFSET ?");
    s.bind(1, owner);
    s.bind(2, limit);
    s.bind(3, offset);
    std::vector<Debt> out;
    while (s.next())
      out.push_back(read(s));
    return out;
  }
  std::optional<Debt> debt(const std::string &owner, std::int64_t id) {
    auth::Statement s(db(), "SELECT id,friend,note,date,amount_cents FROM "
                            "friend_debts WHERE username=? AND id=?");
    s.bind(1, owner);
    s.bind(2, id);
    if (!s.next())
      return std::nullopt;
    return read(s);
  }
  Debt createDebt(const std::string &owner, const crow::json::rvalue &body) {
    fields(body, {"friend", "note", "date", "amount_cents"});
    auto name = text(body["friend"], 120, true),
         note = text(body["note"], 1000), date = text(body["date"], 10, true);
    auto cents = number(body["amount_cents"], -database::kMaxAmountCents,
                        database::kMaxAmountCents);
    if (cents == 0)
      throw auth::Error(400, "Debt amount must be nonzero");
    database::validateTransaction({name, std::nullopt, date, cents});
    auth::Statement s(
        db(),
        "INSERT INTO friend_debts(username,friend,note,date,amount_cents) "
        "VALUES(?,?,?,?,?)");
    s.bind(1, owner);
    s.bind(2, name);
    s.bind(3, note);
    s.bind(4, date);
    s.bind(5, cents);
    s.next();
    return {sqlite3_last_insert_rowid(db()), name, note, date, cents};
  }
  bool removeDebt(const std::string &owner, std::int64_t id) {
    auth::Statement s(db(),
                      "DELETE FROM friend_debts WHERE username=? AND id=?");
    s.bind(1, owner);
    s.bind(2, id);
    s.next();
    return sqlite3_changes(db()) == 1;
  }
};
} // namespace budgy::pages
