# Budgy

A C++-based student budgeting application.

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

On first run the server creates `budgy.db` in the working directory, along with the `categories` and `transactions` tables. The database file is gitignored, so every developer has their own local copy.

### API

| Method | Endpoint        | Description                                              |
|--------|-----------------|----------------------------------------------------------|
| POST   | `/transactions` | Add a transaction                                        |
| GET    | `/transactions` | List all transactions, newest first, with category name  |

**POST `/transactions`**

`name`, `amount_cents`, and `date` are required. `category_id` is optional. Amounts are stored in cents to avoid floating-point rounding errors.

```bash
curl -X POST http://localhost:18080/transactions \
  -H "Content-Type: application/json" \
  -d '{"name":"Metro","amount_cents":4250,"date":"2026-10-01","category_id":1}'
```

Returns `201` with `{"id": <new id>}`, or `400` if a required field is missing or `category_id` doesn't exist.

**GET `/transactions`**

```bash
curl http://localhost:18080/transactions
```

```json
[
  {"id": 1, "name": "Metro", "amount_cents": 4250, "date": "2026-10-01", "category": "Groceries"}
]
```

Transactions without a category come back as `"Uncategorized"`.