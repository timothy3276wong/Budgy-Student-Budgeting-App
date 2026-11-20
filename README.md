# Budgy

Team Qt application connected to the shared C++ backend.

**Windows:** open `frontend-qt/Budgy/Budgy.pro` in Qt Creator, select a Qt 6 Desktop kit and build. Create your own application account and sign in. The backend is already running at https://ttinker.net/budgy-debug/; no local database or SSH access is needed.

- [Client usage](MIDDLEWARE_QUICKSTART.md)
- [All team modules and integration decisions](backend/docs/team-integration.md)
- [Backend build/deployment](backend/README.md)
- [Live API reference](https://ttinker.net/budgy-debug/api-docs)

Shared development branch: `main`. The integrated Qt app connects to the existing server by default. Original teammate branches are retained unchanged; their exact downloaded versions are recorded in `backend/docs/team-source-versions.json`.

Budget Wrapped is integrated too: it shows last month until the current month’s last day. Use fictional expenses in the matching month when testing.
