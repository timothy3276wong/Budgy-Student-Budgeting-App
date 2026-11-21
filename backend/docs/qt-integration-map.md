# Qt frontend ↔ C++ backend integration

Audited against locally available main `8c5b5cb` and branch `sprint/qt-auth-breun`.
Fetching the university GitLab currently fails for missing credentials; this is not a claim about un-fetched team work.

## What the frontend team implemented

| Existing Qt component | Original state | Integrated behavior |
|---|---|---|
| Login / CreateAccount | UI and navigation | Register, authenticate, display failures, clear password, revoke session on logout |
| Transactions (Raman's merged page) | Sample rows, add dialog, filters and category dropdown | HTTP list/create/update; dropdown uses server category IDs; saves before refreshing |
| Dashboard (Anna's merged refactor) | Sample metrics, donut, recent transactions, section navigation | Owner-scoped server aggregates and recent transactions; monthly expense/income; recorded net balance |
| BudgetGoals | Sample category spending/limits; three disabled buttons | Add category; edit monthly/category limits; select month; spending computed from transactions |
| ProfileMenu | Placeholder account identity; local avatar | Authenticated username and role; logout; avatar remains local-only |
| StudentHub / FriendsDebt | Empty constructor and TODO | Still unimplemented; no fictitious API or sample data |
| BudgetWrapped | Slide recap built from sample data | `GET /api/wrapped`; Refresh and auto-load on show, sign-in and data changes; loading and error slides |

The React folder is not the active Qt integration target. `/budgy-debug/` is an auxiliary API lab, not the frontend team's Qt work.

## Data contract

HTTPS base: `https://ttinker.net/budgy-debug/`. Override in Qt using `BUDGY_API_BASE_URL`.
All protected endpoints use `Authorization: Bearer <token>`; writes additionally require
`Content-Type: application/json` and `X-Budgy-Request: 1`. Owner is derived only from the session.

- `GET /api/categories` → array of `{id,name}` for this account.
- `POST /api/categories` with `{name}` → 201 `{id,name}`. Case-insensitive duplicates per owner return 409.
- Transaction create/update uses `category_id: null` for Uncategorized, otherwise an ID returned for this account. Foreign IDs return 400. Existing transaction CRUD contract is unchanged.
- `GET /api/finance?month=YYYY-MM` → `month`, `recorded_balance_cents` (all recorded dates), `income_cents` and `spent_cents` (selected calendar month), `budget_configured`, `budget_cents`, `uncategorized_cents`, `categories: [{id,name,limit_cents,spent_cents}]`, `recent_transactions` (latest five across all dates).
- `PUT /api/finance` with `{month,limit_cents,category_id:null}` saves the monthly total limit; a category ID saves that category's limit. 204 on success. Nonnegative integer cents, maximum 100000000000. Zero is allowed. Months and categories remain independent.
- `GET /api/wrapped?month=YYYY-MM` → `month`, `budget_configured`, `budget_cents`, `categories: [{id,name,limit_cents}]`, `transactions: [{id,name,date,amount_cents,category_id,category}]` (every row dated in that month, oldest first, signed cents; Uncategorized has `category_id: null`), `truncated` (true past 10000 rows). Powers Budget Wrapped.
- Monthly spending counts only negative transactions; income counts positive transactions. Transactions store the user's date without timezone conversion. Net balance is not a bank-account balance.
- Finances aggregate **all** matching rows, independent of the Transactions screen's current 100-row listing limit.
- Categories start empty; create them from Budget & Goals. No guessed ownership of legacy categories. No category deletion/rename API yet.

`ApiClient::dataChanged` refreshes Transactions, Dashboard and BudgetGoals after successful writes.
`sessionChanged` clears prior user data; callbacks from an earlier login generation are ignored.
Errors include the request ID for matching `journalctl -u budgy-debug` logs.
No secrets or tokens are logged. API documentation is at `/budgy-debug/api-docs`.

## Backend team's remaining work

`backend/src/Goals.cpp` and `goals.h` are not wired into CMake's service and cannot be called as a completed module:

- Header declares pointer APIs while implementation defines references, and names differ (`totalSpent` vs `getTotalSpent`).
- `getUserId`, `spentInCat`, `getTotalSpent` have empty bodies; goal persistence is marked TODO.
- The global user lookup does not model concurrent authenticated requests.

This integration implements the **monthly/category budget controls already present in the Qt page**.
It does not claim that savings goals, goal progress/status, or student loans/debts are complete.
To integrate the goals module next, pass explicit authenticated owner IDs and a repository into the module,
align the header/implementation, add goal IDs and persistence, then agree on the currently missing Qt goal controls.
The teammate's Goals files are retained unchanged for that work.

## Demo and debugging

Run `scripts/run-qt-demo.sh`. Use a registered account, create a Groceries category in Budget & Goals,
set a monthly limit, add a purchase in Transactions, change its category, then open Dashboard and Budget & Goals.
Log out and back in to demonstrate persistence; a different account must start with its own data.
All application/backend business logic added here is C++ (Qt/Crow/SQLite); Python is only an acceptance-test harness.

Build/test: see `SPRINT_DEMO.md`. Tests additionally exercise category ownership, exact cents,
month boundaries, budget persistence across service restart, Qt category selection, Edit Budget dialogs,
Dashboard refresh, and account-switch clearing.

Deployment keeps the existing `/budgy/` service and database separate. Migration adds only
`finance_category_owners`, `finance_budgets`, `finance_category_limits`; category/transaction schema remains intact.
No shared-main push or merge has been performed.
