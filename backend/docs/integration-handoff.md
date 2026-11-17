> Historical database-layer handoff (October 24). For the current deployed Qt/API system, start with [the backend integration guide](backend-integration.md) and [the Qt feature map](qt-integration-map.md). Statements below about missing authentication, HTTP, categories and deployment describe the original data-layer milestone.

# Transaction persistence handoff

## Ownership

Breun owns the C++ SQLite connection, transaction repository, migrations and
data-layer verification. Route wiring, authentication and Qt changes remain with
their respective contributors. This example is not an HTTP server or login flow.

## Demonstrate locally

From the repository root, build and test as described in the backend README.
Use a NEW disposable directory; do not point the write demo at application data.

```sh
demo_dir=$(mktemp -d)
./backend/build/sqlite/budgy_db_init "$demo_dir/budgy.db" backend/sql
./backend/build/sqlite/budgy_repository_demo write "$demo_dir/budgy.db"
./backend/build/sqlite/budgy_repository_demo read "$demo_dir/budgy.db"
./backend/build/sqlite/budgy_db_init "$demo_dir/budgy.db" backend/sql
./backend/build/sqlite/budgy_repository_demo read "$demo_dir/budgy.db"
```

The write phase demonstrates CRUD, owner isolation and invalid-date rejection.
The read phase runs in a separate process and verifies the exact retained values.
Re-initializing must preserve those values. Repeating write refuses existing demo
rows rather than resetting them. The synthetic demo identities do not prove login
security. Leave the directory in place for meeting evidence or remove only that
disposable directory manually afterwards.

## Contract for the route contributor

- Link `budgy_sqlite`; use the existing public `TransactionRepository` interface.
- Resolve the database path explicitly. `.env` is not automatically loaded.
- Use a separate connection per worker; the repository borrows it.
- Obtain the opaque user ID from verified server-side authentication, not JSON.
- JSON `amount_cents` is a signed integer: expenses negative, income positive.
  Do not multiply cents by 100 a second time. UI dollars must be converted once.
- Map `category_id` to `std::optional<int64_t>`; omitted/null means uncategorized.
  Positive IDs must exist in `categories`; that table is not seeded automatically.
- `category` in the response is a joined display name, not a category ID.
- List takes `limit` 1–100 and nonnegative `offset`, ordered date DESC then ID DESC.
- `find`/`update` return nullopt and `remove` returns false for both missing and
  other-user rows. Do not reveal which case occurred.
- Validate JSON types before calling the library. Invalid arguments can map to
  HTTP 400; missing rows to 404. Database errors must not become HTTP 200 with an
  empty list. The current runtime_error does not distinguish busy/FK/I/O errors;
  use a generic server error unless the team agrees on typed error handling.
- Keep database error details out of client responses. No route implementation
  or status-code contract has been merged by this handoff.

## Questions for today's meeting

1. Confirm the team is allowed C++17; the syllabus names C++14. This branch uses
   optional/filesystem and is NOT claimed C++14-compatible.
2. Agree on one persisted category-ID/name list; the Qt names and current SQL table
   need a shared mapping. Decide who owns category initialization.
3. Confirm the account identifier supplied by the authentication owner and the
   integration date. Token creation alone is not credential/token verification.
4. Agree with the route contributor on JSON/error responses and small integration
   tasks; leave UI changes to the Qt contributor.
5. Select a transaction story for the next integrated demonstration. Do not mark
   the end-to-end story complete until the actual Qt/API/auth path is tested.

## Known boundaries

No UI, HTTP routes, login, budget goals, monthly summaries or remote deployment
are implemented here. The database file is not encrypted by this library; user
filters prevent cross-user application access but not access by the OS file owner.
Protect the file and avoid storing real financial data in demonstration fixtures.

## Local verification — October 24, 2026

Arch Linux, GNU C++ 16.2.1, SQLite 3.54.0. Built with
`-Wall -Wextra -Wpedantic -Werror`; all four CTest cases passed. The deployment
case was also rerun verbosely to inspect CRUD/isolation/persistence output.
Windows/vcpkg and actual HTTP/Qt/authentication integration remain unverified.

Meeting update (only use after reviewing and understanding the changes):

> My C++ SQLite data layer already supported CRUD, validation and user-scoped
> access. This iteration adds a standalone integration example and automated
> deployment checks, including data retention after restarting and re-running
> initialization. The four local test suites pass. I have documented the API
> assumptions and persistence design; the next step is to agree on category IDs
> and authenticated user IDs with the route and authentication contributors.
