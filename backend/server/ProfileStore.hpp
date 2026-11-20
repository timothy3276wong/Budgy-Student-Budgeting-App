#pragma once
#include "AuthStore.hpp"
#include <crow.h>
namespace budgy::profile {
class Store {
  std::unique_ptr<sqlite3, decltype(&sqlite3_close)> connection_{nullptr,
                                                                 sqlite3_close};
  sqlite3 *db() { return connection_.get(); }
  static void validate(int width, int height, const std::string &encoded) {
    if (width < 1 || width > 96 || height < 1 || height > 96)
      throw auth::Error(400, "Avatar dimensions must be 1-96 pixels");
    const auto bytes = width * height * 4;
    if (encoded.size() != static_cast<size_t>(4 * ((bytes + 2) / 3)))
      throw auth::Error(400, "Avatar pixel length mismatch");
    if (encoded.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqr"
                                  "stuvwxyz0123456789+/=") != std::string::npos)
      throw auth::Error(400, "Invalid avatar encoding");
    std::vector<unsigned char> decoded(encoded.size());
    const int size = EVP_DecodeBlock(
        decoded.data(), reinterpret_cast<const unsigned char *>(encoded.data()),
        static_cast<int>(encoded.size()));
    if (size < 0 || size < bytes || size > bytes + 2)
      throw auth::Error(400, "Invalid avatar encoding");
    std::string canonical(4 * ((bytes + 2) / 3) + 1, '\0');
    EVP_EncodeBlock(reinterpret_cast<unsigned char *>(canonical.data()),
                    decoded.data(), bytes);
    canonical.resize(encoded.size());
    if (canonical != encoded)
      throw auth::Error(400, "Invalid avatar encoding");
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
        "CREATE TABLE IF NOT EXISTS auth_avatars(username TEXT PRIMARY KEY "
        "REFERENCES auth_users(username),width INTEGER NOT NULL CHECK(width "
        "BETWEEN 1 AND 96),height INTEGER NOT NULL CHECK(height BETWEEN 1 AND "
        "96),rgba_base64 TEXT NOT NULL CHECK(length(rgba_base64)<=49152));",
        nullptr, nullptr, nullptr));
  }
  crow::json::wvalue avatar(const std::string &owner) {
    auth::Statement s(
        db(),
        "SELECT width,height,rgba_base64 FROM auth_avatars WHERE username=?");
    s.bind(1, owner);
    crow::json::wvalue out;
    out["avatar"] = nullptr;
    if (s.next()) {
      out["avatar"]["width"] = s.integer(0);
      out["avatar"]["height"] = s.integer(1);
      out["avatar"]["rgba_base64"] = s.text(2);
    }
    return out;
  }
  crow::json::wvalue save(const std::string &owner, int width, int height,
                          const std::string &encoded) {
    validate(width, height, encoded);
    auth::WriteTransaction tx(db());
    auth::Statement s(db(), "INSERT INTO auth_avatars VALUES(?,?,?,?) ON "
                            "CONFLICT(username) DO UPDATE SET "
                            "width=excluded.width,height=excluded.height,rgba_"
                            "base64=excluded.rgba_base64");
    s.bind(1, owner);
    s.bind(2, width);
    s.bind(3, height);
    s.bind(4, encoded);
    s.next();
    auto out = avatar(owner);
    tx.commit();
    return out;
  }
  void remove(const std::string &owner) {
    auth::Statement s(db(), "DELETE FROM auth_avatars WHERE username=?");
    s.bind(1, owner);
    s.next();
  }
};
} // namespace budgy::profile
