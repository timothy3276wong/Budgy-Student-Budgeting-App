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

## Budget Wrapped

`../WrappedPageTest.pro` builds `BudgetWrappedTest`. Its local HTTP fixtures test
account switches, immediate hiding of old financial details, old/out-of-order
replies, HTTP/malformed-response errors, expired sessions and calendar boundaries.
It needs no cloud accounts. On Linux:

```sh
mkdir -p build/wrapped-tests
cd build/wrapped-tests
qmake6 ../../frontend-qt/Budgy/WrappedPageTest.pro
make -j2
QT_QPA_PLATFORM=offscreen ./BudgetWrappedTest
```

The commands start at the repository root. `SprintSmoke.pro` also exercises the
real Wrapped page against the local C++ service: expense cents, correct month,
Refresh, updates, no configured limits and two-account isolation.

## Profile storage

`../ProfilePageTest.pro` uses local HTTP fixtures to exercise delayed replies
across account switches, failed saves and session expiry. Build/run it like the
Wrapped fixture target, using `build/profile-tests` and `ProfilePageTest`.
`SprintSmoke.pro` also saves a picture through the actual ProfileMenu upload path,
reads it from a second ApiClient, signs in again, switches accounts and removes it.
The HTTP acceptance suite verifies raw pixels in SQLite and after server restart.
The application does not load or save an avatar via QSettings or local AppData.
