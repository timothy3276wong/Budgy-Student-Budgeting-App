# Group meeting — November 16, 2026

## Say this

“I connected the team's Student Hub and Friends & Debts pages to our C++ server.
They now save per account instead of relying on this computer. Student Hub also
checks for changes from another device before overwriting a plan.

Everyone can use the same ApiClient methods for login, reading and saving. You
don't need to install a database or manage tokens. I'd like one teammate to try
the integration branch on Windows and each page owner to review their adapter.”

## Show this (2–3 minutes)

1. Sign in. In Student Hub add an academic year, semester and a course. Click Save.
2. In Friends & Debts, add a fictional $24.50 lunch entry.
3. Sign out and back in: both remain. Show Dashboard's related totals/entries.
4. Sign into a second account: it has its own empty plan and debts.

## Coordinate

- Ask Student Hub and Friends & Debts owners to review their existing UI + the new
  adapter behavior (explicit Save for plans, immediate Add/Delete for debts).
- Ask one Windows teammate to build and try sign-in/save/sign-out/sign-in.
- Agree how to bring the integration branch into main without discarding newer
  Transactions/Dashboard UI or the working API bindings. No main merge is claimed.
- Clarify future debt sharing separately: a friend's name is currently a label,
  not a registered-user link. Budget Wrapped is still a teammate placeholder.

See [quick setup](MIDDLEWARE_QUICKSTART.md) and [local validation](DEMO_START_HERE.md).
