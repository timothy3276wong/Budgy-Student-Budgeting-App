# Team server integration

Active shared branch: `main`. Integration source: `integration/team-server-breun`. Downloaded **all 14 current GitLab branches** on 2026-11-10. Every ZIP's embedded Git commit ID matches the branch head; exact versions and archive checksums are in [team-source-versions.json](team-source-versions.json). Original archives and extracted code are retained locally outside this worktree.

| Team source | Integration |
|---|---|
| `main` c2915fed / merged `transactions-db` | Models, Database, CategoryRepository and TransactionRepository adapted and compiled. Active list/create/category PATCH handlers use them with explicit authenticated ownership. Existing update/delete share the same ledger. |
| `tokensystem-ep` cb9c9516 | `Budgy::Auth::UserStore` becomes a database-backed adapter. Registration accepts email; login/verify return stable profile IDs. Existing durable session validation remains in force. |
| `Megan_Goals_Backend` b91d569c | Goal rules and real goal forms/cards retained. Server supplies owner and spending; goals and savings edits persist in SQLite. |
| `yash` cbdddcb5 | Add Category and Edit Budget forms retained. Category setup and complete budget changes save atomically. Entered existing spending becomes an explicit transaction. |
| `dashboard_frontend` | Dashboard/profile/shared layout retained; dashboard reads real summaries, profile uses the signed-in username/email. |
| `backend/server-db-breun` | Existing migrations, ownership validation, initialization and transaction CRUD remain the persistence foundation. |
| `sprint/qt-auth-breun` | Existing server, Qt client, HTTPS deployment and account isolation retained, including the subsequent local transport fixes. |
| `QT_Frontend_Setup`, `Frontend_Authentication_Pages` | Existing Qt structure and authentication UI retained and connected. |
| `Raman_Front`, `budget-goals` | Transaction and budget UI contributions are represented by their newer Qt versions. |
| `Frontend_CSS_Reorganization`, `Frontend_Directory_Set_Up` | Historical React/layout work retained in the source snapshots. The requested integration target is the current Qt app, not deployment of an old React fork. |
| `backend-password-ep` | Earlier token work is superseded by tokensystem-ep's interface and the persistent account/session adapter. |

## Resolved differences

- Owner comes from the authenticated session. The original global/in-memory user, transaction and goal stores are not used on the server.
- Category IDs come from the current account's category list. Fixed IDs 1–5 cannot safely identify each user's categories in an existing shared database.
- The token branch's API shape is adapted, but its development JWT signing constant and single-pass password hashing are not deployed. Existing PBKDF2 hashes and expiring/revocable opaque sessions remain compatible with current accounts.
- Registration returns the nested `user` profile but still requires a subsequent login. Qt registration and login use the same ApiClient. Email is stored/displayed, not verified.
- Canonical routes use `/api/...`. `/transactions`, `/transactions/{id}` PATCH and `/categories` remain authenticated compatibility aliases. Errors are JSON and writes still require `X-Budgy-Request: 1`.
- Goal rules use UTC calendar dates. Spending progress includes negative transactions between the goal start date and the earlier of today/deadline. Savings progress is the explicitly saved amount.
- Existing schemas/data are preserved. New additive tables: `auth_profiles` and `finance_goals`.

## Build and verification

Open `frontend-qt/Budgy/Budgy.pro` in Qt Creator with Qt 6 Desktop/C++17. Windows runtime still needs verification on a Windows machine. The existing server endpoint is configured in ApiClient.

Backend: configure CMake with `BUDGY_BUILD_MANAGEMENT=ON`, Crow and standalone Asio (pinned setup in management-service.md), then build and run CTest. `budgy_management` is the actual service binary; `budgy_backend` also builds the same authenticated implementation when management is enabled.

- `team_repository`: tests the adapted teammate SQL code, including ownership, categories, ordering and failures.
- `goal_rules`: tests Megan's rules, calendar boundaries and invalid amounts.
- `management_http`: real HTTP checks for old and new interfaces, atomic writes, isolation and restart persistence.
- `validate_api_contract.py`: checks real requests/responses against all 29 OpenAPI operations.
- Qt `SprintSmoke.pro`: exercises the actual Add Category, Edit Budget, Create Goal and Edit Goal dialogs, transactions, login/logout and account isolation.
- Qt `ApiClientTest.pro`: local fixtures check credential destination restrictions and invalid/network/server responses without cloud writes.

Student Hub, Friends & Debts and Budget Wrapped were still empty in the November 10 downloaded Qt sources. On November 16, remote main `7af8a28` has new Student Hub and Friends & Debts implementations; those newer pages were subsequently adapted in this branch (see the additional page adapters section below). See [meeting notes](../../MEETING_UPDATE.md) for the persistence and merge decisions. Budget Wrapped now loads from `GET /api/wrapped`. This integration does not certify production security or implement arbitrary remote code execution.

## Current deployment

Activated `/opt/budgy-management/releases/20261110-team-integration` through
`budgy-debug.service` on 2026-11-10. Before activation, a consistent database backup
was created and the real database snapshot was migrated in isolation; existing
user/transaction/category counts were preserved. The live database passed its
SQLite quick check. The original management service and the other existing apps
remained active.

Evidence in `sprint-evidence/team-*`: seven backend suites pass; 149 real HTTP
assertions cover all 29 contract operations; client safety checks pass; the actual
team Qt dialogs pass against both a disposable local service and public HTTPS.
The public test uses newly generated synthetic accounts and fictional data only.

## November 16 local recheck

Rebuilt the C++ and Qt targets and reran all seven backend suites, the 149-assertion
HTTP/29-operation contract check, client fixtures and actual Qt widget tests. All
passed locally. `scripts/check-local-integration.py` now provisions a disposable
local backend and cleans it up after the Qt test; it does not write to the cloud.
The old demo entry document now points to the integrated team app. No deployment
or merge into main was performed. The initial recheck recorded the new remote UI work; the additional adapter work below then connected the existing pages.

## November 16: additional page adapters

Imported the existing Student Hub, StudentHub stylesheet and shared Qt includes
from main `7af8a28` (Student Hub source `84ee9ec`); imported Friends & Debts UI
from the same main, including its `7af8a28` update. These are adaptations of team
UI work, not new page implementations. Existing integrated Transactions and
Dashboard API behavior is retained rather than overwritten with main's local UI.

- `TeamPageStore.hpp` adds owner-scoped `student_plans` and `friend_debts` tables.
- Student plans: typed nested JSON, bounded counts/text/amounts, integer cents and
  thousandths of credits, atomic revision checks to reject stale/concurrent writes.
- Debts: typed create/list/read/delete, server-generated IDs, validated dates and
  nonzero signed cents; authenticated ownership on every query. No bank transfers
  or automatic sharing with another account.
- Named ApiClient methods hide transport/session details. Existing teammate forms
  call them. Student Hub explicitly saves; failed validation leaves edits editable;
  conflicts/uncertain writes require reload. Debts commit before displaying success.
- Session switches clear both pages; late replies and modal actions from the old
  account are discarded. No ownerless local file is read or uploaded.
- Dashboard receives Student Hub totals and recent server debt records while
  retaining its existing transaction-based monthly summary.
- Nginx's Budgy debug limit is 64KiB to accommodate plans; the C++ service and SDK
  retain 8KiB for other writes. No other application's request limit changes.

The OpenAPI contract is now 0.4.0 with 35 operations. Local real-HTTP coverage now
has 188 counted assertions plus the concurrent save race. Widget checks include
both new teammate forms, conflict handling, invalid-input recovery and account
switching. Budget Wrapped loads from `GET /api/wrapped`. Windows runtime is unverified.

### Deployment and verification

Published `/opt/budgy-management/releases/20261116-team-pages` to the existing
`budgy-debug.service`. A consistent backup preceded changes; migration of a private
snapshot as the service user preserved existing table row counts. The live database
passed quick_check. Only Budgy debug's proxy limit changed (8KiB to 64KiB); nginx -t
passed before reload. The old service release and proxy backup remain available.
All seven existing services remained active. Public HTTPS serves the exact local
0.4.0 contract; unauthenticated access to both new collections returns 401.

Local and native-server CTest: 7/7 passed. Local contract run: 188 HTTP assertions,
all 35 operations validated, plus the concurrent save race. Client fixtures: 9
passes including setup/cleanup. Actual Qt widgets: 4 passes including setup/cleanup,
covering both older forms and the two newly connected teammate pages. No synthetic
accounts or records were written to the cloud during this release validation.

## Merge into main — November 16

Merged the integration line based on `7a3b6f5` with team main `7af8a28`, preserving
both histories. Main's new Transactions rows, styling, modal and local paging are
retained. Its hardcoded example records and local-only category changes are
replaced by authenticated list/create/category PATCH calls. Category IDs and
filters now come from the signed-in account. The integration's already adapted
Student Hub, Friends & Debts, budgets, goals and Dashboard are retained.

The original repository test scenarios are preserved and adapted to disposable
fixtures with explicit account owners; no production category seeding is restored.
Both `budgy_management` and `budgy_backend` now build the same secured service
when `BUDGY_BUILD_MANAGEMENT=ON`. The original unscoped route files remain historical
source and are not registered by either service executable. Main's older React
removal is retained; the active Qt entry point is documented in the root README.

Verification: eight CTest suites pass, including the original repository scenarios;
188 HTTP assertions cover all 35 contract operations through the `budgy_backend`
entry point; client fixtures pass; the actual Qt test passes with the newer
Transactions UI, including saved category changes, persistence, budgets, goals,
Student Hub, debts and account isolation. Windows runtime is still unverified.

Read-only comparison confirms the 23 active backend source files match the deployed
service and public OpenAPI 0.4.0 matches main. No service restart or database writes
were needed for this merge. Existing teammates can use main and the existing server.

## Budget Wrapped integration — November 20

Integrated `tim_budget_wrapped_backend` at `1891154`, including Yash's `ea941db`
and `294fead` slide-based Qt UI. Timothy's owner-scoped `/api/wrapped` query and
named `ApiClient::getWrapped` method provide monthly budgets, category limits and
expense rows (positive cents). The contract advances to 0.5.0 / 36 operations.
No new schema is required.

The adapter clears financial models and hides old widgets immediately on session
change, loading and errors. Out-of-order requests cannot restore stale data.
Display-only labels treat merchant names as plain text; rich category lists escape
names. Budget compliance is not claimed when no limits exist. The team's month
rule remains: previous month, switching to current month on its final day.

Added controlled Qt fixtures for delayed replies, session changes/expiry, request
ordering, HTTP/malformed responses and year/leap-month boundaries. The real-HTTP
widget suite also covers Refresh, automatic updates, correct month/cents and owner
isolation with synthetic local records. See `sprint-evidence/wrapped-*` for results.

Deployment: `/opt/budgy-management/releases/20261120-wrapped` is active through
`budgy-debug.service`. A consistent backup was taken first; a private snapshot
started as the real service user preserved counts in all eight existing tables.
The live database passed quick_check. No schema, Nginx or other service changes
were required. Public HTTPS serves the exact 0.5.0 contract and unauthenticated
Wrapped access returns 401. All seven pre-existing services remain active.

Verification on this merge: 8/8 local and native-server CTest suites, 197 HTTP
assertions across all 36 contract operations, 9 client-fixture passes, 6 Wrapped
fixture passes and 5 full Qt widget-suite passes (Qt counts include setup/cleanup).
Tests use local disposable data; public verification creates no cloud accounts or
records. The actual Qt App builds on Linux. Windows runtime remains unverified.

## Account data storage audit — November 20

Audited the active `frontend-qt/Budgy/Budgy.pro` sources. The only remaining local
account-data write was ProfileMenu's shared `profile_picture.png` and QSettings
path. It has been replaced by authenticated GET/PUT/DELETE `/api/profile/avatar`
and an additive `auth_avatars` SQLite table, advancing the contract to 0.6.0.
The UI normalizes images to at most 96×96 RGBA pixels. The C++ server checks
canonical base64, dimensions and exact byte count; no server image decoder, file
paths or external image URLs are needed. The existing 64KiB proxy limit suffices.

| Account data | Server database source |
|---|---|
| Username, email, roles, password hashes | auth_users, auth_profiles |
| Session verification | auth_sessions (token hashes only) |
| Transactions and category assignment | transactions, categories, finance_category_owners |
| Monthly/category budgets | finance_budgets, finance_category_limits |
| Goals, savings progress and deadlines | finance_goals |
| Courses, fees, funding and academic years | student_plans (saved explicitly with revision) |
| Friend labels, debt amounts, notes and dates | friend_debts |
| Profile picture | auth_avatars |
| Dashboard and Wrapped | Derived from the persisted records above, not duplicated local stores |

In-memory UI selections, unsaved form edits and decoded display images are
transient. Client session tokens stay only in memory. Resource QFile reads load
packaged styles, not account data. Existing old avatar/debt files have no reliable
owner and are neither read nor automatically uploaded. Historical standalone
client sources are not included in the active Qt project.

Verification includes actual profile save, another independent client reading the
same picture, relogin, account switching, deletion, failed writes and delayed old
account replies. HTTP checks directly verify synthetic avatar rows in SQLite and
persistence after server restart. Existing business-data persistence and owner
checks remain covered by the full HTTP and Qt suites.

Deployment: `/opt/budgy-management/releases/20261120-profile-db` is active. A
consistent pre-update backup was created; private-snapshot startup preserved row
counts in every existing application table, then added auth_avatars. The real
server contains every required account-data table and passes quick_check. Public
HTTPS matches OpenAPI 0.6.0 / 39 operations and rejects anonymous avatar reads.
All seven existing services remain active. No proxy changes were necessary.

Verification: local/native CTest 8/8, 223 real HTTP assertions across 39 contract
operations, general client fixtures 9 passes, Wrapped fixtures 6, profile fixtures
5, full actual Qt widget suite 6 (Qt counts include setup/cleanup). No synthetic
accounts or pictures were uploaded to the live service during validation.

## Branch review and Wrapped details — November 22

Fetched every current remote branch. `main` had advanced to `2e13b09`, including
Anna's `dashboard_edits` at `110d2fa`; these changes are retained. The only newer
unmerged implementation is `yash_budget_wrapped` at `ce6f1dd`. Other heads are
unchanged historical/adapted branches; their global/in-memory stores are not
reintroduced. See `branch-review-20261122.json` for the reviewed heads.

That branch's Wrapped response conflicts with the previously deployed response:
its month is a string and amounts are signed ledger entries, including income.
The updated page now calls `ApiClient::getWrappedDetails` / `/api/wrapped/details`.
`getWrapped` / `/api/wrapped` retain the old response for installed clients. Both
operations derive data from the same authenticated SQLite stores, with no schema
or account changes. The new contract is 0.7.0 / 40 operations.

The updated page retains signed integer-cent calculations and the teammate's
styling/loading behavior, plus the integrated account-clearing, immediate hiding
of old widgets, plain-text merchant labels, and explicit no-limit wording.
A truncated month is shown as incomplete rather than claiming valid budget totals.
Tests cover exactly 10,000 and 10,001 rows, income exclusion, ownership, legacy
compatibility, delayed responses, profile persistence, and Dashboard tuition/gap.

Deployment: `/opt/budgy-management/releases/20261122-wrapped-details` is active
through the existing `budgy-debug.service`. A consistent database backup and
service-user snapshot check preserved every table and row count. No schema,
Nginx or other application changes were required; quick_check passed and all
seven services remain active. Public HTTPS matches OpenAPI 0.7.0 and both Wrapped
calls remain authenticated.

Verification: 8 local/native backend suites, 234 HTTP assertions over all 40
contract operations, 6 actual Qt-suite passes, 7 Wrapped-fixture passes, 9 client
fixture passes and 5 profile-fixture passes (Qt totals include setup/cleanup).
Windows runtime still requires a teammate's check. Routine tests used disposable
local databases; no synthetic cloud account or financial record was created.
