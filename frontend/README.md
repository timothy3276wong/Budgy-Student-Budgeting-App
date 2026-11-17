# Historical standalone client

The shared team app is `frontend-qt/Budgy/Budgy.pro`. Use that project for the authenticated server connection; see [quick setup](../MIDDLEWARE_QUICKSTART.md). The source below is retained as an earlier standalone client.

# Budgy Frontend (Qt)

Qt 6 Widgets desktop app. Talks to the backend over HTTP at `http://localhost:18080` (see `backend/API.md`).

## Requirements

- Qt 6 with the **Widgets** and **Network** modules (e.g. Desktop Qt 6.x MSVC 2022 64-bit)
- Qt Creator (recommended) or CMake 3.16+

## Build and run

1. Start the backend first (see the root README). Leave it running.
2. In Qt Creator: **File → Open File or Project…** → `frontend/CMakeLists.txt` → pick a Desktop Qt 6 kit → **Configure Project** → **Run** (Ctrl+R).

Command line alternative:

```bash
cmake -S frontend -B frontend/build -DCMAKE_PREFIX_PATH=<Qt install>/6.x.x/msvc2022_64
cmake --build frontend/build
```

## Layout

| File | Purpose |
|---|---|
| `src/main.cpp` | Opens the app window |
| `src/budgyapi.h/.cpp` | All HTTP/JSON calls to the backend; emits signals with the results |
| `src/transactionspage.h/.cpp` | Transactions page UI |

New pages should use `BudgyApi` for backend calls rather than making their own network requests.
