#pragma once
#include "../src/database/SqliteStatement.hpp"
#include <ctime>
#include <fstream>
#include <map>
#include <memory>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <optional>
#include <sstream>
#include <vector>

namespace budgy::auth {
using database::detail::checkSqlite;
using database::detail::Statement;
using database::detail::WriteTransaction;
struct Error : std::runtime_error {
  int status;
  Error(int code, const char *message)
      : std::runtime_error(message), status(code) {}
};
inline std::string hex(const unsigned char *p, size_t n) {
  static const char *digits = "0123456789abcdef";
  std::string result;
  for (size_t i = 0; i < n; ++i) {
    result += digits[p[i] >> 4];
    result += digits[p[i] & 15];
  }
  return result;
}
inline std::string randomHex(size_t n) {
  std::vector<unsigned char> bytes(n);
  if (RAND_bytes(bytes.data(), static_cast<int>(n)) != 1)
    throw std::runtime_error("Random source failed");
  return hex(bytes.data(), n);
}
inline std::string passwordHash(const std::string &password,
                                const std::string &salt) {
  unsigned char bytes[32];
  if (PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
                        reinterpret_cast<const unsigned char *>(salt.data()),
                        static_cast<int>(salt.size()), 600000, EVP_sha256(),
                        sizeof bytes, bytes) != 1)
    throw std::runtime_error("Password hashing failed");
  return hex(bytes, sizeof bytes);
}
inline std::string tokenHash(const std::string &token) {
  unsigned char bytes[32];
  unsigned length = 0;
  if (EVP_Digest(token.data(), token.size(), bytes, &length, EVP_sha256(),
                 nullptr) != 1)
    throw std::runtime_error("Token hashing failed");
  return hex(bytes, length);
}
inline void validateUsername(const std::string &user) {
  if (user.empty() || user.size() > 64 ||
      user.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVW"
                             "XYZ0123456789_-.@") != std::string::npos)
    throw Error(400, "Username must be 1-64 letters, numbers, or _-.@");
}
inline void validatePassword(const std::string &password) {
  if (password.size() < 12 || password.size() > 512 ||
      password.find('\0') != std::string::npos)
    throw Error(400, "Password must contain 12-512 bytes");
}
struct User {
  std::string username, role;
  bool enabled;
  std::int64_t id = 0;
  std::string email{};
};
struct Login {
  User user;
  std::string token;
};
class Store {
  std::unique_ptr<sqlite3, decltype(&sqlite3_close)> connection_{nullptr,
                                                                 sqlite3_close};
  sqlite3 *db() { return connection_.get(); }
  void revoke(const std::string &user) {
    Statement s(db(), "DELETE FROM auth_sessions WHERE username=?");
    s.bind(1, user);
    s.next();
  }

public:
  explicit Store(const std::string &path) {
    sqlite3 *raw = nullptr;
    int code =
        sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READWRITE, nullptr);
    connection_.reset(raw);
    checkSqlite(code);
    checkSqlite(sqlite3_busy_timeout(raw, 3000));
    checkSqlite(
        sqlite3_exec(raw, "PRAGMA foreign_keys=ON", nullptr, nullptr, nullptr));
  }
  // One atomic, additive migration. Existing owner IDs and transaction rows are
  // retained.
  void initialize(const std::string &legacy) {
    WriteTransaction tx(db());
    checkSqlite(sqlite3_exec(
        db(),
        "CREATE TABLE IF NOT EXISTS auth_users(username TEXT PRIMARY KEY, salt "
        "TEXT NOT NULL,"
        " password_hash TEXT NOT NULL, role TEXT NOT NULL CHECK(role IN "
        "('admin','user')),"
        " enabled INTEGER NOT NULL DEFAULT 1 CHECK(enabled IN (0,1)));"
        "CREATE TABLE IF NOT EXISTS auth_sessions(token_hash TEXT PRIMARY KEY, "
        "username TEXT NOT NULL"
        " REFERENCES auth_users(username), expires_at INTEGER NOT NULL);"
        "CREATE INDEX IF NOT EXISTS auth_session_user ON "
        "auth_sessions(username);"
        "CREATE TABLE IF NOT EXISTS auth_metadata(name TEXT PRIMARY KEY);",
        nullptr, nullptr, nullptr));
    Statement migrated(
        db(), "SELECT 1 FROM auth_metadata WHERE name='legacy-import-v1'");
    if (!migrated.next()) {
      std::ifstream file(legacy);
      if (!file)
        throw std::runtime_error(
            "Legacy account file required for first migration");
      std::map<std::string, std::pair<std::string, std::string>> users;
      std::string line;
      while (std::getline(file, line)) {
        std::istringstream row(line);
        std::string name, salt, hash, extra;
        if (!(row >> name >> salt >> hash) || row >> extra)
          throw std::runtime_error("Malformed legacy account");
        validateUsername(name);
        if (salt.size() != 32 || hash.size() != 64 ||
            salt.find_first_not_of("0123456789abcdef") != std::string::npos ||
            hash.find_first_not_of("0123456789abcdef") != std::string::npos ||
            !users.emplace(name, std::make_pair(salt, hash)).second)
          throw std::runtime_error("Invalid legacy account");
      }
      if (users.empty())
        throw std::runtime_error("At least one initial account required");
      const auto owner =
          users.count("breun") ? std::string("breun") : users.begin()->first;
      for (const auto &entry : users) {
        Statement s(db(),
                    "INSERT INTO auth_users(username,salt,password_hash,role) "
                    "VALUES(?,?,?,?)");
        s.bind(1, entry.first);
        s.bind(2, entry.second.first);
        s.bind(3, entry.second.second);
        s.bind(4, entry.first == owner ? std::string("admin")
                                       : std::string("user"));
        s.next();
      }
      checkSqlite(sqlite3_exec(
          db(), "INSERT INTO auth_metadata VALUES('legacy-import-v1')", nullptr,
          nullptr, nullptr));
    }
    checkSqlite(sqlite3_exec(
        db(),
        "CREATE TABLE IF NOT EXISTS auth_profiles(id INTEGER PRIMARY KEY "
        "AUTOINCREMENT,username TEXT NOT NULL UNIQUE REFERENCES "
        "auth_users(username),email TEXT NOT NULL DEFAULT ''); INSERT OR "
        "IGNORE INTO auth_profiles(username) SELECT username FROM auth_users "
        "ORDER BY username;",
        nullptr, nullptr, nullptr));
    tx.commit();
  }
  std::optional<User> find(const std::string &name) {
    Statement s(
        db(),
        "SELECT u.username,u.role,u.enabled,p.id,p.email FROM auth_users u "
        "JOIN auth_profiles p ON p.username=u.username WHERE u.username=?");
    s.bind(1, name);
    if (!s.next())
      return std::nullopt;
    return User{s.text(0), s.text(1), s.integer(2) == 1, s.integer(3),
                s.text(4)};
  }
  User create(const std::string &name, const std::string &password,
              const std::string &role = "user", const std::string &email = "") {
    validateUsername(name);
    validatePassword(password);
    if (email.size() > 254 ||
        email.find_first_of("<>\r\n") != std::string::npos ||
        email.find('\0') != std::string::npos)
      throw Error(400, "Invalid email");
    if (role != "user" && role != "admin")
      throw Error(400, "Invalid role");
    const auto salt = randomHex(16), hash = passwordHash(password, salt);
    WriteTransaction tx(db());
    Statement existing(db(), "SELECT 1 FROM auth_users WHERE username=?");
    existing.bind(1, name);
    if (existing.next())
      throw Error(409, "Username is already taken");
    Statement s(db(),
                "INSERT INTO auth_users(username,salt,password_hash,role) "
                "VALUES(?,?,?,?)");
    s.bind(1, name);
    s.bind(2, salt);
    s.bind(3, hash);
    s.bind(4, role);
    s.next();
    Statement profile(db(),
                      "INSERT INTO auth_profiles(username,email) VALUES(?,?)");
    profile.bind(1, name);
    profile.bind(2, email);
    profile.next();
    const auto id = sqlite3_last_insert_rowid(db());
    tx.commit();
    return {name, role, true, id, email};
  }
  Login login(const std::string &name, const std::string &password) {
    if (password.size() > 512)
      throw Error(401, "Invalid username or password");
    bool found = false, enabled = false;
    std::string salt(32, '0'), storedHash, role;
    { // Release the read lock before expensive hashing and the write
      // transaction.
      Statement s(db(), "SELECT salt,password_hash,role,enabled FROM "
                        "auth_users WHERE username=?");
      s.bind(1, name);
      found = s.next();
      if (found) {
        salt = s.text(0);
        storedHash = s.text(1);
        role = s.text(2);
        enabled = s.integer(3) == 1;
      }
    }
    auto computed = passwordHash(password, salt);
    if (!found || storedHash.size() != 64 ||
        CRYPTO_memcmp(computed.data(), storedHash.data(), 64) != 0 || !enabled)
      throw Error(401, "Invalid username or password");
    const auto token = randomHex(32);
    WriteTransaction tx(db());
    // Recheck credentials/disabled status under the write lock to avoid
    // reset/login races.
    Statement current(db(), "SELECT 1 FROM auth_users WHERE username=? AND "
                            "password_hash=? AND enabled=1");
    current.bind(1, name);
    current.bind(2, computed);
    if (!current.next())
      throw Error(401, "Invalid username or password");
    Statement clean(db(), "DELETE FROM auth_sessions WHERE expires_at<=?");
    clean.bind(1, std::time(nullptr));
    clean.next();
    Statement add(db(),
                  "INSERT INTO auth_sessions(token_hash,username,expires_at) "
                  "VALUES(?,?,?)");
    add.bind(1, tokenHash(token));
    add.bind(2, name);
    add.bind(3, std::time(nullptr) + 8 * 60 * 60);
    add.next();
    tx.commit();
    return {*find(name), token};
  }
  std::optional<User> authenticate(const std::string &token) {
    if (token.size() != 64 ||
        token.find_first_not_of("0123456789abcdef") != std::string::npos)
      return std::nullopt;
    Statement s(db(),
                "SELECT u.username,u.role FROM auth_sessions s JOIN auth_users "
                "u ON u.username=s.username"
                " WHERE s.token_hash=? AND s.expires_at>? AND u.enabled=1");
    s.bind(1, tokenHash(token));
    s.bind(2, std::time(nullptr));
    if (!s.next())
      return std::nullopt;
    return User{s.text(0), s.text(1), true};
  }
  void logout(const std::string &token) {
    Statement s(db(), "DELETE FROM auth_sessions WHERE token_hash=?");
    s.bind(1, tokenHash(token));
    s.next();
  }
  std::vector<User> users(int limit, int offset) {
    if (limit < 1 || limit > 100 || offset < 0)
      throw Error(400, "Invalid page");
    Statement s(db(), "SELECT username,role,enabled FROM auth_users ORDER BY "
                      "username LIMIT ? OFFSET ?");
    s.bind(1, limit);
    s.bind(2, offset);
    std::vector<User> out;
    while (s.next())
      out.push_back({s.text(0), s.text(1), s.integer(2) == 1});
    return out;
  }
  void setEnabled(const std::string &actor, const std::string &target,
                  bool enabled) {
    if (actor == target)
      throw Error(400, "You cannot disable your own account");
    WriteTransaction tx(db());
    Statement s(db(), "UPDATE auth_users SET enabled=? WHERE username=?");
    s.bind(1, enabled ? 1 : 0);
    s.bind(2, target);
    s.next();
    if (sqlite3_changes(db()) == 0)
      throw Error(404, "User not found");
    revoke(target);
    tx.commit();
  }
  void resetPassword(const std::string &user, const std::string &password) {
    validatePassword(password);
    const auto salt = randomHex(16), hash = passwordHash(password, salt);
    WriteTransaction tx(db());
    Statement s(
        db(), "UPDATE auth_users SET salt=?,password_hash=? WHERE username=?");
    s.bind(1, salt);
    s.bind(2, hash);
    s.bind(3, user);
    s.next();
    if (sqlite3_changes(db()) == 0)
      throw Error(404, "User not found");
    revoke(user);
    tx.commit();
  }
};
} // namespace budgy::auth
