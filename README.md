# Budgy

A C++-based student budgeting application: a Qt 6 desktop frontend talking to a Crow + SQLite REST backend.

| Folder | What |
|---|---|
| `backend/` | REST server (C++17, Crow, SQLite) |
| `frontend/` | Desktop app (C++17, Qt 6 Widgets) |

## Backend

The backend is a C++17 REST server built with [Crow](https://crowcpp.org) and SQLite.

### Prerequisites

- CMake 3.20+
- A C++17 compiler (MSVC, GCC, or Clang)
- [vcpkg](https://vcpkg.io). Dependencies (`crow`, `sqlite3`) are listed in `backend/vcpkg.json` and installed automatically during configure.

### Build

Replace the toolchain path with wherever vcpkg is installed on your machine:

```bash
cmake -S backend -B backend/build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build backend/build
```

### Run

```bash
# Windows (Visual Studio generator)
./backend/build/Debug/budgy_backend.exe

# macOS / Linux
./backend/build/budgy_backend
```

Expected output:

```text
[INFO    ] Crow/1.x server is running at http://0.0.0.0:18080 using N threads
```

On first run the server creates `budgy.db` in the working directory, along with the `categories` and `transactions` tables and the five default categories. The database file is gitignored, so every developer has their own local copy.

### Structure

The backend is split into three layers. Each one only talks to the layer below it:

```
Routes        HTTP + JSON: parse and validate input, choose status codes   src/*Routes.cpp
  ↓
Repository    SQL for one table, returns plain C++ structs (Models.h)      src/*Repository.cpp
  ↓
Database      owns the SQLite connection + mutex, creates the schema       src/Database.cpp
```

`src/main.cpp` only wires them together. To add a feature (e.g. budget goals):

1. Add a struct to `include/budgy/Models.h` and the table to `Database::createSchema()`.
2. Add `BudgetGoalRepository.h/.cpp` (SQL only) and `BudgetGoalRoutes.h/.cpp` (HTTP only).
3. Add the `.cpp` files to `budgy_core` in `backend/CMakeLists.txt` and register the routes in `main.cpp`.
4. Add tests in `backend/tests/` and document the endpoints in `backend/API.md`.

### Tests

Repository tests run against an in-memory database (no server needed):

```bash
cmake --build backend/build
ctest --test-dir backend/build -C Debug --output-on-failure
```

### API

See [`backend/API.md`](backend/API.md) for every endpoint, request/response format, and error code.

## Frontend

The frontend is a Qt 6 Widgets app. All backend calls go through `frontend/src/budgyapi.h`.

### Prerequisites

- Qt 6 with the Widgets and Network modules (e.g. Desktop Qt 6.x MSVC 2022 64-bit)
- Qt Creator (recommended)

### Build and run

1. Start the backend (above) and leave it running.
2. In Qt Creator: **File → Open File or Project…** → `frontend/CMakeLists.txt` → pick a Desktop Qt 6 kit → **Configure Project** → **Run**.

If the backend isn't running, the app shows a red "Can't reach the Budgy backend" banner.
