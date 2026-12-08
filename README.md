# Budgy

A budgeting desktop app for university students, built by a 7-person team for ELEC 376 (Software Development Methodology) at Queen's University, Sep – Dec 2026.

Budgy is a **Qt 6 / C++ desktop client** that talks to a **C++ REST server** (Crow) backed by **SQLite**. Each user signs in to their own account and only ever sees their own data.

> This is my copy of the final team code (the `main` branch, with its full history). The original lives on the course's GitLab.

## What it does

| Page | What it's for |
|---|---|
| Login / Create account | Separate accounts with server-side sessions |
| Dashboard | Monthly summaries of spending and budgets |
| Transactions | Add, edit, delete and categorize income and expenses |
| Budget & Goals | Category budgets, spending goals and savings goals |
| Student Hub | Tuition, fees and course-credit planning |
| Friends & Debts | Track money owed to and by friends |
| Budget Wrapped | A Spotify-Wrapped-style slideshow of last month's spending: total spent, number of transactions, top categories, where you spent the most, biggest and smallest purchase |

## Tech stack

- **Client:** C++17, Qt 6 Widgets, Qt Network
- **Server:** C++17, Crow (HTTP/REST), SQLite, CMake, vcpkg
- **API:** 29 operations described in an OpenAPI spec (`backend/web/openapi.json`)
- **Testing:** C++ unit tests (repositories, validation, goal rules), Python HTTP and API-contract tests, Qt widget tests
- **Process:** Agile/Scrum over 12 weeks, GitLab feature branches and merge requests

## My part

I was the team's **Scrum Master** and **back-end lead**: I planned sprints, ran stand-ups and retrospectives, and coordinated code reviews. In the code:

- **Transactions data layer:** the C++ data models, SQLite database layer, transaction and category repositories, and the REST routes to list, create and update them (`backend/include/budgy`, `backend/src`), with unit tests (`backend/tests/RepositoryTests.cpp`). The final app keeps these as its shared transaction ledger.
- **React to Qt:** replaced the team's early React prototype with a C++/Qt desktop client, including the first Transactions page and its API client (`frontend/`).
- **Budget Wrapped back end:** the `GET /api/wrapped` endpoint that returns a month's budget, category limits and expenses in one snapshot, its OpenAPI entry, and HTTP tests for totals, account isolation, invalid months and signed-out requests. I then connected a teammate's Wrapped slides page to it.

## Running it

1. Install Qt 6 with Qt Creator (Desktop kit, C++17).
2. Open `frontend-qt/Budgy/Budgy.pro` in Qt Creator and build.
3. The client connects to the team's server by default (set in `frontend-qt/Budgy/network/ApiClient`). That server was run by a teammate for the course and may no longer be online.

To build and run the server yourself, see [`backend/README.md`](backend/README.md) and [`backend/docs/management-service.md`](backend/docs/management-service.md). API reference: [`backend/API.md`](backend/API.md). How the team's modules fit together: [`backend/docs/team-integration.md`](backend/docs/team-integration.md).

## Repository layout

```
backend/          C++ server: repositories, REST routes, SQL migrations, tests, deployment files
frontend-qt/      Qt 6 desktop client used by the final app (pages, network client, styles, tests)
frontend/         My first Qt transactions client, which replaced the original React prototype
scripts/          Local integration and demo scripts
sprint-evidence/  Test output saved at sprint demos
```

---

## Team README (original)

Team Qt application connected to the shared C++ backend.

**Windows:** open `frontend-qt/Budgy/Budgy.pro` in Qt Creator, select a Qt 6 Desktop kit and build. Create your own application account and sign in. The backend is already running at https://ttinker.net/budgy-debug/; no local database or SSH access is needed.

- [Client usage](MIDDLEWARE_QUICKSTART.md)
- [All team modules and integration decisions](backend/docs/team-integration.md)
- [Backend build/deployment](backend/README.md)
- [Live API reference](https://ttinker.net/budgy-debug/api-docs)

Shared development branch: `main`. The integrated Qt app connects to the existing server by default. Original teammate branches are retained unchanged; their exact downloaded versions are recorded in `backend/docs/team-source-versions.json`.

Budget Wrapped is integrated too: it shows last month until the current month’s last day. Use fictional expenses in the matching month when testing.
