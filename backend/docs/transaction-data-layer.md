# Transaction data layer

## Scope and ownership

`budgy_sqlite` is C++17. L0: transaction values and validation. L1: SQLite
connection, prepared statements and repository. The database initializer is an
administrative entry point. No React, Crow route or JWT implementation is replaced.

Reviewed teammate schema: `origin/transactions-db` at `99bd6e5`.
It uses `categories(id,name)` and
`transactions(id,name,amount_cents,date,category_id)`.
We retain those names and optional category relation, adding nullable `user_id`.
See [deployment](database-deployment.md) before opening the repository.

## Calling from C++

Link to `budgy_sqlite` and include `database/TransactionRepository.hpp`.

```cpp
budgy::database::SqliteConnection connection(databasePath);
budgy::database::TransactionRepository transactions(connection);
auto saved = transactions.create(authenticatedUserId,
    {"Metro", std::nullopt, "2026-10-10", -4835});
auto page = transactions.list(authenticatedUserId, 20, 0);
auto found = transactions.find(authenticatedUserId, saved.id);
auto edited = transactions.update(authenticatedUserId, saved.id,
    {"Metro", std::nullopt, "2026-10-10", -4500});
bool removed = transactions.remove(authenticatedUserId, saved.id);
```

The connection must outlive the repository. Do not move it while borrowed or
share it concurrently across workers. Use a connection per request/worker.
Foreign keys are enabled on every connection. Writers wait up to one second
for locks and then raise an error; no silent success or automatic create retry.

All SQL values are bound parameters. Writes commit before returning; create/update
and their read-back are transactional. Missing/other-user rows return nullopt
for find/update and false for remove. Lists sort by date then ID descending,
limit 1–100, offset >= 0. Legacy unowned rows are not visible.

## Validation and HTTP mapping

- name: 1–200 bytes, not blank, no embedded NUL.
- date: real YYYY-MM-DD calendar date, years 0001–9999.
- amountCents: signed integer cents, magnitude <= 999999999999; zero allowed.
- categoryId: nullopt or positive existing category ID.
- categoryName: joined display name, or Uncategorized for no category.

Match teammate JSON: amount_cents maps to fields.amountCents, category_id to
fields.categoryId, category to categoryName, date/name/id directly.
SQLite IDs are 64-bit; serialize as strings if outside JavaScript safe integers.
Category creation/administration is outside the transaction repository.

Invalid input throws invalid_argument; SQL/connection failures throw
runtime_error; moved-from access throws logic_error. HTTP handlers must translate
errors without leaking internals, and must not represent a DB failure as empty data.

## Authentication boundary

The repository does not authenticate. The route MUST obtain userId from verified
server-side authentication, never request JSON or an unverified token.
It accepts opaque nonblank IDs of 1–128 bytes; no users-table contract is assumed.
Timothy's original GET/POST endpoints are unscoped and must be rewired before
multi-user use. HTTP/JWT/React integration is not completed by this branch.

## Verification

CTest covers calendar/text/money/category validation, real SQLite CRUD,
pagination, ownership isolation, SQL-shaped input, cross-connection persistence,
legacy migration, foreign-key failures and rollback/recovery, lock contention,
connection moves, and invalid paths. Every DB test uses a disposable local file.
The system SQLite build is tested locally; vcpkg/Windows and full HTTP integration
remain unverified.

Local verification on 2026-10-10: strict-warning build and all three CTest
cases passed (38 validation checks, 39 repository checks, connection lifecycle).
The initialization CLI also passed new-database and repeat-run checks.
All three tests also passed with UndefinedBehaviorSanitizer enabled.
AddressSanitizer could not start on this Mac (runtime initialization assertion
in sanitizer_malloc_mac.inc); no ASan memory-safety result is claimed.
