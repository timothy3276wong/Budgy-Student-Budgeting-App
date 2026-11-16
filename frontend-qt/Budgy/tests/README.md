# Client tests

Open `../ApiClientTest.pro` in Qt Creator with a Qt 6 Desktop kit and run it.
These tests use local HTTP fixtures: no cloud account or database is required.
They cover credential destination checks, invalid responses, HTTP/network errors,
redirects, session expiry, late replies after account switches and destroyed pages.

`request()` keeps the existing string-error callback. `requestDetailed()` provides
`ApiError.kind`, `httpStatus`, `requestId` and `outcomeUnknown`. When a write has an
uncertain outcome, reload the data before retrying. Neither API retries writes.
Only relative `api/...` paths on the configured backend are accepted.

`../SprintSmoke.pro` exercises the actual Qt pages against a running backend and
creates test accounts/records. Use a disposable local database for routine testing.

From the repository root, after building the backend and Qt test, run
`python3 scripts/check-local-integration.py` to start a disposable local service,
run the widget test and clean up. The default paths are `build/backend` and
`build/qt-tests/BudgySprintSmoke`; override with `--backend-build` and `--qt-test`.
This test runner was verified on Linux. It does not use the cloud endpoint.

The widget suite now also exercises Student Hub's year/semester/course form and
Save/Reload, stale-revision rejection, validation recovery, and the Friends & Debts
Add form. Logout/login and switching accounts verify that neither page retains
another account's records. No ownerless local debt JSON is read.
