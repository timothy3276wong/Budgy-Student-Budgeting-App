# SQLite deployment

SQLite runs inside the C++ application. Deploy one database file on the same
machine as the backend; there is no separate database server or database port.

## Initialize locally

Run from the repository root after building:

```sh
mkdir -p backend/runtime
./backend/build/sqlite/budgy_db_init backend/runtime/budgy.db backend/sql
```

The C++ initializer applies the base schema, adds ownership if absent, and checks
foreign keys and database integrity. Repeating it on a database it initialized
is safe. Run only one initializer at a time, with backend writers stopped.
The database parent directory must already exist.

For an existing teammate SQLite database: stop writers, make a backup first,
then pass its actual path instead. No database is deleted or reset.
The initializer is for the reviewed teammate schema, not arbitrary databases.
It does not migrate data from PostgreSQL.

## Backend integration

Construct `SqliteConnection` with the absolute database path. Restrict the
directory and database to the backend service account; do not put them in a
public web directory, network share, or Git. Back up while the backend is stopped,
or use SQLite's online backup tooling for a running database.

`BUDGY_DATABASE_PATH` in `.env.example` is a suggested configuration name only.
Neither the existing startup stub nor the library automatically loads .env.
The Crow entry point must read configuration and pass the path explicitly.

The base schema matches `origin/transactions-db` commit `99bd6e5`.
Migration 002 adds nullable `user_id`; old transactions remain intact and
unowned. An administrator must explicitly reconcile ownership before those rows
appear through user-scoped queries. Never assign old rows to the first login.

The old Crow endpoints do not set/filter user_id. They must be connected to
the repository and verified authentication before multi-user deployment.
This branch provides local database deployment, not a deployed public server.
