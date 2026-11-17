#pragma once
#include "../../server/AuthStore.hpp"

// Server adapter for tokensystem-ep cb9c9516. Keep the teammate's user-store
// entry point while replacing process-local users/tokens with the shared store.
// A database path is required; callers cannot create a second in-memory account
// system.
namespace Budgy::Auth {
using User = budgy::auth::User;
using Login = budgy::auth::Login;
class UserStore {
  budgy::auth::Store store_;

public:
  explicit UserStore(const std::string &database) : store_(database) {}
  bool usernameExists(const std::string &name) {
    return store_.find(name).has_value();
  }
  User registerUser(const std::string &name, const std::string &email,
                    const std::string &password) {
    return store_.create(name, password, "user", email);
  }
  Login login(const std::string &name, const std::string &password) {
    return store_.login(name, password);
  }
  std::optional<User> findByUsername(const std::string &name) {
    return store_.find(name);
  }
};
} // namespace Budgy::Auth
