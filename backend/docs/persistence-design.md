# Persistence design notes for the team SDD

Scope: Breun's transaction persistence contribution, not the entire system SDD.
Adapt this section to the team's RAD, diagram notation and contribution table.
Implemented behaviour and planned integration are distinguished below.

## Persistent Data Management

Budgy's transaction data-access module is implemented in C++17 using SQLite.
SQLite is embedded in the backend process; it is not a separate network service.
The module exposes a TransactionRepository so callers do not embed SQL in UI or
route code. The deployed database path is supplied explicitly by the caller.

The `categories` table stores `id` (primary key) and `name`. The `transactions`
table stores `id` (primary key), `name`, signed `amount_cents`, calendar `date`,
nullable `category_id` (foreign key) and nullable `user_id`. One category can
classify many transactions; a transaction can instead be uncategorized. A logical
user owns many transactions, but no users table or account foreign key exists in
this module: the authentication contributor must supply the account-ID contract.

Amounts use integer cents to avoid floating-point storage errors; positive values
represent income and negative values expenses. Dates use YYYY-MM-DD and are
validated as actual calendar dates before writes. Names, IDs and amount bounds
are validated at the repository boundary. Bound SQL parameters separate values
from SQL syntax. Validation is an application guarantee, not a claim that all
existing or externally written database rows satisfy these rules.

The repository supports create, find, list, update and remove. Lists are scoped to
one user, sorted by descending date and ID, and paginated with limit/offset. An
index on `(user_id, date DESC, id DESC)` supports this access pattern. Create and
update wrap the write and read-back in one database transaction. Failed writes
roll back and propagate an exception rather than returning successful empty data.

Each worker owns its SQLite connection; repositories borrow that connection and
must not outlive it. Connections enforce foreign keys and wait up to one second
for a database lock. Exhausted waits produce an error; callers decide whether a
retry is safe. In particular, blindly retrying a create could duplicate a record.

The initializer applies the reviewed base schema and adds ownership if absent,
then checks foreign keys and integrity. Repeating initialization on a compatible
database preserves its records. Legacy rows with no owner remain unowned and are
excluded from user-scoped queries. Ownership must not be guessed at first login.
Writers should be stopped and an existing database backed up before migration.

## Access Control

Implemented: each transaction query filters on the supplied user ID. Reading or
updating another user's ID returns the same missing result as a nonexistent row;
deleting it returns false. Tests verify these behaviours with separate identities.

Planned integration: the authentication component must verify credentials or a
token, resolve a trusted account ID, and pass that ID to the repository through
the request handler. A user ID from JSON or an unverified token is not trusted.
The repository does not itself implement registration, password hashing, token
validation or transport security. Synthetic test identities are not real logins.

The database is not encrypted by this module. Deployment must restrict file access
to the backend account and keep the file outside public/static directories and
version control. Application-level ownership checks do not prevent an OS user
who can read the database file from inspecting its contents.

## Class and sequence diagram inputs

- `TransactionInput`: name, optional category ID, date and integer amount cents.
- `Transaction`: ID, TransactionInput fields and category display name.
- `TransactionRepository`: CRUD/list operations; borrows one SqliteConnection.
- `SqliteConnection`: noncopyable owner of the SQLite handle; releases it on exit.
- Repository operations depend on transaction validation and prepared statements.

Proposed create sequence (route/auth portion is not yet implemented here):

1. Qt submits a transaction request to the API.
2. Authentication verifies identity; failure ends the request before repository use.
3. The handler validates request types and converts the payload to TransactionInput.
4. TransactionRepository validates input and starts a write transaction.
5. A prepared INSERT stores the fields with the trusted account ID.
6. The repository reads the scoped row back and commits.
7. The API returns the saved transaction; Qt refreshes its display.

On validation or database failure, the caller receives an exception and must
report failure without treating it as a successful save. Qt/API participants
and their exact interfaces need agreement with their owners before final diagrams.

## Evidence and remaining work

Existing tests cover validation, CRUD, ownership, pagination, foreign-key failures,
rollback, lock contention and cross-connection persistence. The new deployment
test also checks initialization, a standalone CRUD demo, reading from a separate
process, repeat initialization, refusal to reset demo data, and CLI failures.
See the handoff for reproducible commands and current build evidence.

Route/auth/Qt integration, category seeding ownership and the permitted C++
standard still need team confirmation. This document does not claim those tasks
are complete. Include the official rubric in the final SDD and record actual
contributors/reviewers; do not assign colleagues contributions they have not made.
