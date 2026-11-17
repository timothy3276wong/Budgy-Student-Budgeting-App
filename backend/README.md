# Current team integration

See [team integration](docs/team-integration.md) for every downloaded branch and how its code is connected. The actual service is `budgy_management`, built with `-DBUDGY_BUILD_MANAGEMENT=ON`; `budgy_backend` is a compatible executable name for the same authenticated service. Qt clients use the deployed service and do not need to build a backend locally.

## Frontend/backend team starting point

Read [Backend integration](docs/backend-integration.md) for the deployment model, existing C++ layers, Qt calling example and new-feature workflow. The complete live contract is [openapi.json](https://ttinker.net/budgy-debug/openapi.json); human-readable docs are [API reference](https://ttinker.net/budgy-debug/api-docs).

## Sprint integration

The shared session-authenticated testing API is https://ttinker.net/budgy-debug/.
See [Sprint demo and team handoff](../SPRINT_DEMO.md) for the Qt launch command,
acceptance evidence, API docs, and remaining team work. The older `/budgy/`
deployment described below is a separate legacy management instance.

# Budgy backend

C++17 SQLite data-access layer and database initialization tool.
Build the shared authenticated service with `-DBUDGY_BUILD_MANAGEMENT=ON`; the data-layer-only build remains available without Crow.

- [API, schema compatibility and integration](docs/transaction-data-layer.md)
- [Database deployment](docs/database-deployment.md)
- [Runnable demo and teammate handoff](docs/integration-handoff.md)
- [Persistence design notes for the team SDD](docs/persistence-design.md)

## Build and test

Install CMake, a C++17 compiler, and SQLite development headers.
Ubuntu: `sudo apt-get install cmake g++ libsqlite3-dev`.
macOS: Xcode Command Line Tools provide SQLite; install CMake separately.
The team's vcpkg `unofficial-sqlite3` package is also supported.

From the repository root:

```sh
cmake -S backend -B backend/build/sqlite
cmake --build backend/build/sqlite
ctest --test-dir backend/build/sqlite --output-on-failure
```

Tests create their own temporary SQLite databases. No credentials, database
server, or environment variables are required; no tests are skipped.
The deployment test exercises the initializer and demo in separate processes,
including repeat initialization with existing data. `examples/RepositoryDemo.cpp`
is a standalone C++ caller, not a replacement for teammates' route or UI work.

## Optional authenticated management webpage

Breun's opt-in Crow service adds account-scoped HTTP CRUD and a small browser
management page without changing team login screens. See
[management-service.md](docs/management-service.md) for dependencies, local setup,
API contract, verification and deployment boundaries. The current deployment is https://ttinker.net/budgy/; see the deployment record in that document.
