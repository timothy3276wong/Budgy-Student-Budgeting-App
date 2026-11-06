# Backend integration: team entry point

## Where the work runs

```text
Teammate's computer                       Breun's server
Qt page -> ApiClient -> HTTPS JSON -> Crow routes + session guard
                                      -> C++ business/repository functions
                                      -> SQLite database
Qt page <- callback  <- JSON result <-------------------------
```

The persistent service is `budgy-debug.service`; Nginx exposes HTTPS at
`https://ttinker.net/budgy-debug/`. The database is `/var/lib/budgy-debug/budgy.db`.
Starting Qt does not deploy or restart the server. It starts a client of this service.

## Frontend handoff

1. Read https://ttinker.net/budgy-debug/api-docs and the complete request/response
   contract at https://ttinker.net/budgy-debug/openapi.json (OpenAPI 3.0.3, contract 0.2.0).
   Source of that contract: `backend/web/openapi.json`.
2. Add `frontend-qt/Budgy/network/ApiClient.h/.cpp` to the Qt build (`QT += network`).
   They are already included in this branch's `Budgy.pro`.
3. Call `login()` once, then use `request()` for an operation. The client sends
   tokens, verification headers and JSON, applies timeouts, reports server errors
   with request IDs, and discards callbacks from previous login sessions.
4. Tokens stay in memory. Context must be the page/dialog QObject so closing it
   disconnects its callback. UI updates happen in the callback, not immediately.
5. The server derives ownership from the session. Never send a user_id.

Example in a Qt page method (the page inherits QWidget):

```cpp
#include "../network/ApiClient.h"
#include <QJsonArray>

// After successful login; this is a remote call, not a local database read.
ApiClient::instance()->request("GET", "api/transactions?limit=50&offset=0", {}, this,
    [this](const QJsonValue& result, const QString& error) {
        if (!error.isEmpty()) {
            // Put error into this page's error label. It includes a request ID.
            return;
        }
        const auto rows = result.toArray();
        // Render rows using this page's existing widgets.
    });

// -2450 cents = a $24.50 expense. Use a real ID from api/categories if categorized.
ApiClient::instance()->request("POST", "api/transactions",
    {{"name", "Groceries"}, {"date", "2026-11-06"},
     {"amount_cents", qint64(-2450)}, {"category_id", QJsonValue::Null}}, this,
    [this](const QJsonValue& savedRow, const QString& error) {
        if (!error.isEmpty()) return; // Display error and retain form input.
        // Success: savedRow contains the server ID. Close dialog or render row.
    });
```

Actual working usage is in Login.cpp, Transactions.cpp, Dashboard.cpp and BudgetGoals.cpp.
Callbacks are asynchronous: never block the GUI waiting for the server.
`sessionChanged` clears account-specific state; `dataChanged` refreshes dependent pages.
The web lab is optional for debugging. Qt and the web lab use the same backend contract.

## What the earlier C++ layers do

| Existing layer | Job | Current use |
|---|---|---|
| `database/Transaction.hpp` | Domain input types, integer cents, date validation | Request validation and repository operations |
| `SqliteConnection` / SQL migrations | Open/configure database; establish schema | Server startup and per-request connections |
| `TransactionRepository` in `budgy_sqlite` | User-scoped CRUD; parameterized SQL; atomic writes | All deployed transaction endpoints |
| `AuthStore` | Accounts, password hashes, sessions, admin roles | Session guard and auth/account endpoints |
| `FinanceStore` | Owner-scoped category/budget persistence and aggregation | Categories, Dashboard and BudgetGoals endpoints |
| Crow route adapter | Decode/validate JSON, resolve authenticated identity, call C++, encode results | `ManagementServer.cpp` |
| Qt `ApiClient` | HTTPS transport, session state, async result/error delivery | Existing Qt pages |

The C++ function library remains useful **inside the server**. A desktop process
cannot directly call a function in a remote server's address space. The HTTP
adapter makes selected business operations remotely callable. It does not replace
those functions. Linking SQLite into every frontend would instead create local
per-device storage, not the shared server system requested here.

Current FinanceStore/AuthStore contain persistence and some business logic together.
This is a functioning sprint structure, not a claim that every module is already
split into independent production-quality services. Extract pure business rules
when a real module needs them; do not add wrappers with no responsibility.

## Adding a feature (backend + frontend workflow)

1. Agree on a user-visible operation and its input, success result and errors.
   Update `openapi.json` as a proposal first. Do not advertise a new route as live
   until its implementation is deployed. Not every private C++ helper needs a URL.
2. Reuse/implement the C++ business operation. Pass the authenticated owner explicitly;
   do not use a global current user. Keep HTTP types out of reusable domain code where practical.
3. If persistent data changes, add an additive, tested migration. Preserve existing
   rows; take a database backup before deploying a schema change.
4. Add the Crow route adapter in `ManagementServer.cpp`. Resolve identity using
   `app.get_context<Guard>(req).user`; validate JSON and permissions before calling
   the business/repository operation. Existing middleware covers authentication,
   request size, write verification and request IDs. Never return raw SQL errors.
5. Test operation behavior plus real HTTP: invalid input, unauthorized access,
   cross-user attempts, success, persistence and the agreed response fields.
6. Build a new release on the server, run tests, back up the DB, switch
   `/opt/budgy-management/debug-current`, restart only `budgy-debug`, and check health.
   A changed local C++ source file has no effect on the running server until deployed.
7. Frontend calls that operation through ApiClient and handles loading/success/error.
   Verify the actual Qt page against the deployed service before calling it complete.

Example: a future savings-goal feature needs agreed create/list/update operations,
a persistent owner-scoped goal record and the team's goal calculation functions.
It does not need a second server, its own authentication, a separate database per
page, or exposure of every internal helper. Those endpoints are intentionally absent
from the live contract until implemented.

## Current completeness and access

The shared interaction infrastructure and accounts, transactions, categories,
monthly budgets and financial summaries work. The full business backend is **not**
finished: see `qt-integration-map.md` for incomplete savings-goal code and empty pages.
The integration branch is based on locally available main `8c5b5cb`. Fetch currently
requires university GitLab credentials; newer un-fetched teammate changes are unknown.
No shared-main push or merge has been made.

Backend developers can run the same CMake service locally, use synthetic accounts on
the shared server, and send the request ID/time/endpoint/status when server logs are
needed. Service-log access is currently through Breun's SSH account; public API access
does not confer shell access. Do not distribute root/private keys to integrate a client.

Specification format reference: https://spec.openapis.org/oas/v3.0.3.html

## Verified contract

The OpenAPI document passes the OpenAPI specification validator. All 18 operations
also pass request/response schema checks against the actual C++ server, within the
100-assertion HTTP acceptance suite. Evidence: `sprint-evidence/api-contract-tests.txt`.
Re-run in a Python test environment containing `jsonschema`:

```sh
python backend/tests/validate_api_contract.py /path/to/budgy_management /path/to/budgy_db_init backend
```

This checks the implemented contract; it does not claim unimplemented goals are complete.
