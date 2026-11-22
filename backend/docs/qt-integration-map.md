# Qt pages and the shared C++ backend

Use `main` and `frontend-qt/Budgy/Budgy.pro`. All existing team pages now use the
shared `ApiClient`; teammates do not need a local database or SSH credentials.

| Team module | Server connection |
|---|---|
| Login / registration / profile | Persistent accounts and revocable sessions; username/email and profile picture from the signed-in account |
| Transactions | Main's row/modal UI; list/create/category PATCH with server category IDs |
| Dashboard | Recorded transaction totals, recent debts and Student Hub totals |
| Budget & Goals | Category/month limits, persisted savings goals and transaction-based spending progress |
| Student Hub | Owner-scoped plan with explicit Save and revision conflicts |
| Friends & Debts | Owner-scoped Add/Delete; no ownerless local JSON import |
| Budget Wrapped | Yash's slides + Timothy's `GET /api/wrapped/details?month=YYYY-MM`; signed ledger rows, expense totals calculated in integer cents |

Wrapped uses last month until the current month's last day. Signing out or
switching account immediately hides the previous summary. Loading/error states
contain no cached financial details; replies from older requests are ignored.
No budget limits configured is shown explicitly, rather than claiming compliance.

[Minimal setup](../../MIDDLEWARE_QUICKSTART.md) · [Method signatures](../../frontend-qt/Budgy/network/ApiClient.h) · [Contract](../web/openapi.json)

Validation uses temporary local accounts/databases. Backend CTest and the contract
runner exercise owner isolation and month boundaries; Qt SprintSmoke exercises
actual forms. WrappedPageTest additionally controls delayed/error replies and
account changes. Windows runtime still needs a Windows teammate's verification.
The `/budgy/` management instance remains separate from `/budgy-debug/`.

ProfileMenu now reads/writes `auth_avatars` through the shared client. It no longer
uses QSettings, AppDataLocation or profile_picture.png. Only static stylesheets
are read from application resources; image selection is an explicit input action.

November 22: adopted the updated `yash_budget_wrapped` API shape as a separate
read operation. The original Wrapped endpoint is retained for installed clients.
Anna’s merged Dashboard tuition/gap and authentication-message edits are preserved
and checked with the actual Qt workflow.
