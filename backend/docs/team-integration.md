# Team server integration

Branch: `integration/team-server-breun`. Downloaded **all 14 current GitLab branches** on 2026-11-10. Every ZIP's embedded Git commit ID matches the branch head; exact versions and archive checksums are in [team-source-versions.json](team-source-versions.json). Original archives and extracted code are retained locally outside this worktree.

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

Backend: configure CMake with `BUDGY_BUILD_MANAGEMENT=ON`, Crow and standalone Asio (pinned setup in management-service.md), then build and run CTest. `budgy_management` is the actual service binary; the old `budgy_backend` startup stub is not the server entry point.

- `team_repository`: tests the adapted teammate SQL code, including ownership, categories, ordering and failures.
- `goal_rules`: tests Megan's rules, calendar boundaries and invalid amounts.
- `management_http`: real HTTP checks for old and new interfaces, atomic writes, isolation and restart persistence.
- `validate_api_contract.py`: checks real requests/responses against all 29 OpenAPI operations.
- Qt `SprintSmoke.pro`: exercises the actual Add Category, Edit Budget, Create Goal and Edit Goal dialogs, transactions, login/logout and account isolation.
- Qt `ApiClientTest.pro`: local fixtures check credential destination restrictions and invalid/network/server responses without cloud writes.

Student Hub, Friends & Debts and Budget Wrapped were still empty in the November 10 downloaded Qt sources. On November 16, remote main `7af8a28` has new Student Hub and Friends & Debts implementations; those newer pages are not yet included in this integration branch. See [meeting notes](../../MEETING_UPDATE.md) for the persistence and merge decisions. No implementation of those missing features is claimed. This integration does not certify production security or implement arbitrary remote code execution.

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
or merge into main was performed. New remote UI work is recorded in the meeting
notes rather than silently overwritten.
