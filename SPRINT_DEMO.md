# Sprint demonstration: shared C++ backend + existing Qt UI

See [the frontend/backend integration map](backend/docs/qt-integration-map.md) for audited team components, data contracts and remaining Goals-module gaps.

## Ready to show

- Team API / testing page: **https://ttinker.net/budgy-debug/**
- API reference: **https://ttinker.net/budgy-debug/api-docs**
- Health check: **https://ttinker.net/budgy-debug/api/health**
- Local integration branch: `sprint/qt-auth-breun`.
- Checkout: `/home/hostsjim/Projects/Elec376_F26_group4-sprint-demo`.
- Qt executable: `build/qt-sprint/Budgy` (built and tested on nekoarch, Qt 6.12).

Run from a terminal:

```sh
/home/hostsjim/Projects/Elec376_F26_group4-sprint-demo/scripts/run-qt-demo.sh
```

The script builds the existing Qt project and connects it to the shared HTTPS
backend. It does not start a replacement web UI. On another machine, open
`frontend-qt/Budgy/Budgy.pro` in Qt Creator with Qt 6 and build normally.
`BUDGY_API_BASE_URL` can override the endpoint; HTTPS is required except localhost.

## Three-minute live demo

1. Open the health URL: show that the C++ service and database are reachable.
2. Open Qt, use Create Account to register a unique synthetic test username and
   a password of at least 12 characters. Email is explicitly not connected yet.
3. Sign in. The existing Transactions page loads real records from the server.
   Show the account name / role in its live-backend status line.
4. In Budget & Goals, add a Groceries category and set a monthly budget.
   Use the existing Add Transaction dialog and select Groceries: `Sprint groceries`, Purchase, `$24.50`.
   The server stores `amount_cents: -2450`; the table shows `-$24.50`.
5. Open Dashboard and Budget & Goals to show live monthly spending and budget progress.
   Change a transaction category and confirm both pages update.
   Sign out from the profile menu and sign back in. The saved transaction remains.
6. Sign in with a second test account. Its list is empty; it cannot request the
   first account's record by guessing its ID. The acceptance test covers that 404.
7. Open the web testing page with the first account. It sees the same record,
   because Qt and the web lab use the same C++ API and SQLite database.
8. Give teammates the testing URL and API reference. They can create separate
   accounts and test API calls without sharing admin credentials.

## What to say in the sprint meeting

> I deployed a running C++ backend over HTTPS with SQLite persistence. I connected
> our existing Qt login, Transactions, Dashboard and monthly budget UI to it. We can register, sign in, add a
> transaction, sign out and back in, and see the saved data. Different users are
> isolated by the backend. There is also a separate shared testing environment
> and API reference so the backend team can debug and integrate their features.

## Delivered scope and evidence

- C++ account storage, salted password hashing, expiring opaque bearer sessions,
  logout and password-change revocation, ordinary/admin roles.
- API uses the existing C++ TransactionRepository and migration/schema work.
  This is integrated existing persistence, not a new parallel transaction store.
- Registration always creates a normal user. Admin account listing, creation,
  enable/disable are available; normal users receive 403. Admin transaction
  requests remain owner-scoped; admins cannot browse everyone's financial rows.
- Auth tables and sessions are persisted in SQLite. Legacy owner IDs/data are
  preserved by an additive, one-time migration, covered by tests.
- Every API response has X-Request-Id; logs contain request ID, path and status,
  without passwords, bearer tokens or request bodies. Send the request ID when
  reporting a bug. The lab displays it with API errors.
- Local and Ubuntu server builds passed with strict warnings; all five backend
  CTest suites passed, including **98 real HTTP assertions** for authentication, ownership, CRUD, calendar aggregation and budget persistence.
- Automated Qt test exercised the actual Login widgets and Add Transaction modal
  against both a local fixture and the public HTTPS endpoint. It verified wrong
  password rejection, exact cents, saved data after re-login, cross-user denial,
  normal-user admin denial and logout. It rendered a screenshot from the Qt app.
- Evidence: `sprint-evidence/backend-tests.txt`, `server-tests.txt`, `qt-local-test.txt`,
  `qt-public-https-test.txt`, and `qt-public-https.png`. Current finance integration evidence: `qt-finance-local-test.txt`, `qt-finance-public-test.txt`, `finance-server-tests.txt`, and `qt-live-dashboard.png`.
- The 401 warnings in the Qt test report are expected negative tests. The
  offscreen-platform warning concerns test rendering, not a backend failure.

## Team debugging instructions

Use base URL `https://ttinker.net/budgy-debug/` and the API reference above.
Post JSON with `Content-Type: application/json` and `X-Budgy-Request: 1`.
After login, add `Authorization: Bearer <token>` to authenticated calls.
Keep the token in memory; never send it in an issue, chat, or URL.

Example payloads (use your own synthetic account):

```json
{"username":"my_sprint_test","password":"choose-a-unique-test-password"}
```

```json
{"name":"Groceries","date":"2026-11-06","amount_cents":-2450,"category_id":null}
```

There is a 30-attempt/minute budget shared across login and registration for this
small public lab. Ordinary authenticated API requests remain usable. Invalid
credentials are 401; missing/other-user rows are 404; admin-only access is 403;
validation is 400 and duplicate usernames are 409. The lab has its own DB and
service; `/budgy/` remains the previous management instance with separate data.
This lab is for synthetic integration data, not personal financial records.

Server operations (Breun, via existing SSH key; do not share root credentials):

```sh
systemctl status budgy-debug --no-pager
journalctl -u budgy-debug -n 100 --no-pager
journalctl -u budgy-debug --since '10 minutes ago' --no-pager
```

Service listens only on `127.0.0.1:18081`; Nginx handles HTTPS and the prefix.
DB: `/var/lib/budgy-debug/budgy.db`; data directory 0700, DB/credential files 0600.
Code: `/opt/budgy-management/debug-current` points to the sprint release.
The initial admin is `breun`, imported from the provisioned owner. If needed, run
`backend/deploy/set-debug-admin-password.sh` on nekoarch to choose its password
privately. This affects only the debug database and revokes its prior sessions.
Teammates do not need an administrator account to register or test their own data.

## Explicit limits / next team work

- Login, Transactions, Dashboard and monthly/category budgets are connected. Savings goals are not integrated; StudentHub, FriendsDebt and BudgetWrapped are empty team placeholders. Dashboard explicitly marks their data as unavailable.
- Qt supports list/create and category updates. Delete and full transaction editing remain API/web-lab only. Qt shows the latest 100 records; Dashboard/budget sums use all matching database rows.
- Categories are per-account and are created from Budget & Goals. Qt sends actual category IDs; Uncategorized uses null. Email verification/reset emails,
  admin GUI expansion and public production signup are outside this demo scope.
- Source base is the locally fetched origin/main at 8c5b5cb. A new fetch required
  GitLab authentication and could not refresh it. No teammate branch was merged
  into shared main; nothing was pushed. Review the small Qt integration diff
  before bringing it into the team's current branch. A Qt-only patch is in
  `sprint-evidence/qt-integration.patch`; it includes the new API client and test.
- The existing project uses C++17; this does not establish instructor approval
  of the earlier syllabus's C++14 wording.
