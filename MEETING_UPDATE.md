# Group meeting — November 16, 2026

## What to say

“The integration branch connects our existing login, transactions, Dashboard,
budgets and goals to the C++ backend. This week I rechecked that build and tested
the actual Qt forms with a temporary local database: saving, signing back in and
keeping accounts separate all passed. I also added a repeatable local check so
we can test without adding records to the shared server.

I checked the latest main too. Student Hub and Friends & Debts now have real UI,
but those newer pages are not connected to the shared backend in this integration
branch yet. I'd like to agree on their data fields and who reviews each connection
before we merge, so we preserve everyone's UI work.”

## Demonstrate

Use the [2–3 minute steps](DEMO_START_HERE.md): sign in, add an expense, show
Dashboard and a goal, sign back in, then show the second account has separate data.
This demonstrates the existing integrated functionality; it is not a claim that
all these features were newly built this week.

## Decisions for the team

- **Merge review:** choose reviewers for `integration/team-server-breun` against
  main `7af8a28`. Reconcile Transactions, Dashboard and `budgy.cpp` deliberately;
  replacing these files wholesale could discard either newer UI or working API calls.
- **Student Hub owner + backend maintainer:** agree which course/tuition/funding
  fields must persist, and how its totals should affect Dashboard. Current main
  publishes totals through Qt signals; no shared-server persistence is wired there.
- **Friends & Debts owner + backend maintainer:** agree debt fields and whether
  a friend is just a name or another registered account. Current main writes one
  `friend_debts.json` file without an account-specific path; it needs ownership
  and account-switch handling before inclusion in the authenticated app.
- **Windows check:** ask one teammate to build the integration branch in Qt Creator,
  register/sign in, save an expense, then sign out and back in. Send the error text
  or screenshot if it fails. Linux testing does not verify Windows packaging.

Budget Wrapped remains a placeholder in the reviewed sources. No new feature
scope or teammate implementation is assigned by these notes.

## Verification on November 16

- C++ backend and Qt app/test targets rebuilt successfully on Linux.
- CTest: **7/7 passed**, including the real HTTP acceptance suite.
- Contract run: **149 HTTP assertions**, all **29 operations** matched request/response schemas.
- Client fixture tests: **9 passed**, including setup/cleanup.
- Actual Qt widget test via `scripts/check-local-integration.py`: **3 passed**,
  including setup/cleanup; real category/budget/goal dialogs, persistence and isolation.
- No cloud data writes, service changes or deployment in this check.
- Remote fetched November 16: main `7af8a28`, Student Hub `84ee9ec`,
  Raman/Friends & Debts `f6d5f6e`; integration baseline `478b1fb` unchanged remotely.

Results apply to the tested integration branch, not to an untested merge with main.
