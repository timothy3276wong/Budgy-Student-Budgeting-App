# Team app: quick demonstration

Use branch `integration/team-server-breun` (GitLab ZIP is also fine).
Open `frontend-qt/Budgy/Budgy.pro` in Qt Creator with a **Qt 6 Desktop** kit and run.
The app connects to the existing server; teammates do not need a local database.
Windows runtime still needs a teammate's Windows-machine check.

## Two to three minutes

1. **0:00–0:30:** Sign in with your own prepared test account.
2. **0:30–1:10:** In Transactions, add “Meeting groceries”, a $24.50 expense dated today. Open Dashboard and show the updated expense total.
3. **1:10–1:50:** In Budget & Goals, set a monthly budget. Create a savings goal, edit its saved amount and show the updated card.
4. **1:50–2:20:** Log out and sign back in. Show that the transaction, budget and goal remain.
5. **2:20–2:50:** Sign into a second test account and show its empty transactions. Explain that account isolation and invalid input rejection are also tested automatically.

Prepare two personal test accounts before the meeting (passwords: at least 12 characters).
Use fictional data only. Manual use of the default endpoint saves test records on
the shared server. Do not use someone else's account or repeatedly register
accounts during rehearsal. If the server is unavailable, show the local test result
and say that the live demonstration is unavailable.

## Local verification (backend maintainer)

After building the backend and `frontend-qt/Budgy/SprintSmoke.pro`, run from the repository root:

```sh
python3 scripts/check-local-integration.py
```

This starts the built C++ service on loopback with a temporary database, exercises
the actual Qt forms, stops the service and removes the database afterward. It
sets the local endpoint for the test process only, with no cloud writes.
Custom build paths: `--backend-build PATH --qt-test PATH`.
The runner was checked on Linux; Windows teammates only need the Qt app and shared backend.

It tests wrong-password rejection, transactions, Dashboard totals, category and
budget forms, goal forms, logout/login persistence, account isolation and admin
access denial. Server restart persistence and invalid HTTP inputs are checked
separately by `management_http` in CTest.

See [middleware usage](MIDDLEWARE_QUICKSTART.md) and [meeting notes](MEETING_UPDATE.md).
The older standalone demo remains in `demos/middleware/`; it is not the current
team app entry point.
