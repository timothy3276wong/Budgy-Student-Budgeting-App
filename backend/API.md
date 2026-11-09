# Budgy Backend API

Base URL: `http://localhost:18080`

All request and success-response bodies are JSON. Error bodies (`4xx`/`5xx`) are **plain text**.

## Running the backend

The backend must be running before the frontend can talk to it.

```bash
cmake -S backend -B backend/build -DCMAKE_TOOLCHAIN_FILE=<vcpkg path>/scripts/buildsystems/vcpkg.cmake
cmake --build backend/build
./backend/build/Debug/budgy_backend.exe     # run from the repo root
```

On first run it creates `budgy.db` in the current folder, with the tables and the default categories. Each machine has its own local database (it is gitignored), so you start with no transactions.

## Data conventions

| Field | Type | Rule |
|---|---|---|
| `amount_cents` | integer | Money is always in **cents**. **Negative = expense, positive = income.** `-$42.50` → `-4250`. Convert user input with `qRound64(dollars * 100)` (Qt) / `Math.round(dollars * 100)` (JS); don't truncate. |
| `date` | string | Must be `YYYY-MM-DD`. Lists are sorted by this string, so other formats sort wrong. |
| `category_id` | integer or `null` | Optional. Must be one of the ids from `GET /categories`. |

## Default categories

Created automatically with fixed ids, so they're the same on every machine:

| id | name |
|---|---|
| 1 | Income |
| 2 | Expenses |
| 3 | Student Fees |
| 4 | Groceries |
| 5 | Housing |

## Endpoints

### `GET /categories`: list categories

Returns `200`:

```json
[ { "id": 1, "name": "Income" }, { "id": 2, "name": "Expenses" }, ... ]
```

### `POST /transactions`: add a transaction

Header: `Content-Type: application/json`

```json
{ "name": "Metro", "amount_cents": -4250, "date": "2026-10-01", "category_id": 4 }
```

`name`, `amount_cents`, `date` are required; `category_id` is optional.

| Status | Body | Meaning |
|---|---|---|
| `201` | `{"id": 7}` | Created; `id` is the new transaction's id |
| `400` | `need name, amount_cents, date` | A required field is missing |
| `400` | `name and date must be strings` | Wrong type |
| `400` | `amount_cents must be a whole number of cents` | e.g. sent `42.5` or `"4250"` |
| `400` | `FOREIGN KEY constraint failed` | `category_id` doesn't exist |

### `GET /transactions`: list all transactions

Returns `200`, newest date first (same-day: newest added first):

```json
[
  { "id": 7, "name": "Metro", "amount_cents": -4250, "date": "2026-10-01", "category_id": 4, "category": "Groceries" },
  { "id": 6, "name": "Old import", "amount_cents": -1999, "date": "2026-09-30", "category_id": null, "category": "Uncategorized" }
]
```

### `PATCH /transactions/<id>`: change a transaction's category

```json
{ "category_id": 5 }
```

Send `null` to clear the category.

| Status | Body | Meaning |
|---|---|---|
| `200` | `{"id": 7}` | Updated |
| `400` | `need category_id` / `category_id must be an integer or null` | Bad body |
| `400` | `FOREIGN KEY constraint failed` | `category_id` doesn't exist |
| `404` | `no transaction with that id` | |

## Known limitations

- No way to add, rename or delete categories; only the five defaults exist.
- No delete, and no editing of name/amount/date, for transactions yet.
- **Browser frontends (React/Vite): CORS.** The backend doesn't send CORS headers. Desktop clients (Qt) aren't affected.
