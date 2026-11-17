# Account-scoped management service (Breun, November 6)

This opt-in C++ service adds a small browser UI and authenticated transaction CRUD
on top of the existing repository. It does not replace the team's Qt/React login
pages or merge their branches. Current origin/main (8c5b5cb) has placeholder login
handlers; backend-password-ep creates a token but does not verify credentials or
incoming requests. Its hardcoded signing key is not used here.

## Build

Linux deployment target. Requires C++17, SQLite development files, OpenSSL development
files, Crow and standalone Asio. Existing targets still build without Crow when
BUDGY_BUILD_MANAGEMENT is OFF (the default). C++17 is already in main's CMake;
this does not resolve instructor approval of the earlier C++14 syllabus wording.

One reproducible dependency setup from repository root (build/ is ignored):

```sh
mkdir -p build/deps
git clone https://github.com/CrowCpp/Crow.git build/deps/Crow
git -C build/deps/Crow checkout 575146274a8f1d8b7a455b71566325d5b15699ad
git clone https://github.com/chriskohlhoff/asio.git build/deps/asio
git -C build/deps/asio checkout 12e0ce9e0500bf0f247dbd1ae894272656456079
cmake -S build/deps/Crow -B build/deps/crow-build \
  -DASIO_INCLUDE_DIR="$PWD/build/deps/asio/asio/include" \
  -DCMAKE_INSTALL_PREFIX="$PWD/build/deps/install" \
  -DCROW_BUILD_EXAMPLES=OFF -DCROW_BUILD_TESTS=OFF
cmake --install build/deps/crow-build
cmake -S backend -B build/management -DBUDGY_BUILD_MANAGEMENT=ON \
  -DCMAKE_PREFIX_PATH="$PWD/build/deps/install" \
  -DASIO_INCLUDE_DIR="$PWD/build/deps/asio/asio/include"
cmake --build build/management -j2
ctest --test-dir build/management --output-on-failure
```

Crow is v1.2.1 and Asio is asio-1-30-2 at the commits above. Dependencies are
not vendored. Crow application/middleware reference:
https://crowcpp.org/master/guides/app/ and https://crowcpp.org/master/guides/middleware/.

## Run locally

Use a NEW private data directory for initial setup. Back up an existing database
before migrations; never run demo writers on real data. No accounts are seeded.

```sh
umask 077
mkdir -p "$HOME/.local/share/budgy-management"
build/management/budgy_db_init "$HOME/.local/share/budgy-management/budgy.db" backend/sql
# Bash: password is read silently, passed through stdin, not command arguments/history.
read -rsp 'New management password (at least 12 characters): ' budgy_password
printf '\n'
printf '%s\n' "$budgy_password" | build/management/budgy_management \
  --provision "$HOME/.local/share/budgy-management/accounts" breun
unset budgy_password
build/management/budgy_management \
  "$HOME/.local/share/budgy-management/budgy.db" \
  "$HOME/.local/share/budgy-management/accounts" "$PWD/backend/web" 18080
```

Open http://127.0.0.1:18080/ and use the browser's HTTP Basic sign-in prompt.
Passwords are salted PBKDF2-HMAC-SHA256 (600,000 iterations); accounts file must
be private (0600). Provisioning appends accounts and refuses duplicate usernames.
Provision one at a time while service is stopped, then restart. Usernames are
stable ownership IDs: do not delete/reassign a username to a different person.
These management accounts are separate from the team's future application accounts.

Basic authentication has browser-managed credential caching, not a logout session.
For demonstrations use a private browser window and close all private windows to
end that session. Do not put real credentials in URLs. There is no signup,
password reset, account deletion or global administrator access.

## API contract

All registered routes, including HTML/JS/CSS, require verified HTTP Basic auth.
`GET /api/me` returns `{ "username": "breun" }`.

- `GET /api/transactions?limit=50&offset=0`: array, limit 1–100, offset >= 0.
- `POST /api/transactions`: create, returns full record with status 201.
- `GET /api/transactions/{id}`: full record.
- `PUT /api/transactions/{id}`: replace transaction fields, returns full record.
- `DELETE /api/transactions/{id}`: status 204 with no body.

POST/PUT require exact `Content-Type: application/json`. Every mutation requires
`X-Budgy-Request: 1`; cross-site Fetch Metadata is rejected and no CORS permission
is granted. Supported body:

```json
{"name":"Groceries","date":"2026-11-06","amount_cents":-2450,"category_id":null}
```

Unknown fields (including user_id) are rejected. Owner always comes from verified
server credentials. Missing and other-user records both return 404. Other statuses:
400 invalid input, 401 missing/invalid auth, 403 failed request verification,
413 body over 8 KiB, 429 after ten failed credentials per minute (global budget),
500 database failure with generic error. The small global failure budget can delay
all users after repeated failed login attempts; intended for a few provisioned
accounts. It is not a general public signup/login service.

Responses contain id, name, date, amount_cents, category_id and joined category.
No category editor is included. New UI entries are uncategorized; editing preserves
an existing category ID. Team category mapping remains a separate integration task.
The browser uses signed integer cents, textContent for untrusted descriptions,
pagination, edit/delete and explicit error messages. No real financial data was used.

To integrate team auth later, replace Guard's verified-credential resolution with
the agreed verified identity provider; keep the repository owner argument and
status contract. Never accept a raw user ID or unverified JWT subject as identity.

## Deployment configuration

The service always binds 127.0.0.1. Use an existing HTTPS reverse proxy on the
selected server, or an SSH tunnel for a private demo. Do not expose HTTP Basic
credentials over public HTTP. Do not publish the database or accounts as static
files. Crow's automatic static directory is disabled; only three fixed assets
are served. Set the proxy request-body limit to 8 KiB as well: the application
check occurs after Crow has received the request body.

`backend/deploy/budgy-management.service` is an uninstalled systemd user-unit
template. It assumes the source/build is at ~/apps/budgy and data is in
~/.local/share/budgy-management; adjust to the actual inspected host. It starts
only the management executable and never runs migrations or seeds data at boot.
A reverse proxy location for a confirmed, dedicated HTTPS virtual host can use:

```nginx
location / {
    client_max_body_size 8k;
    proxy_pass http://127.0.0.1:18080;
    proxy_set_header Host $host;
    proxy_set_header Authorization $http_authorization;
}
```

This is a fragment for review, not a command to overwrite an existing site.
Confirm existing host, service user, domain, TLS and occupied ports first. The production deployment below uses the existing HTTPS listener. No firewall
changes or shared-main push were performed.

## Local verification evidence

GNU C++ 16.2.1, SQLite 3.54.0, OpenSSL 3.6.5, strict
`-Wall -Wextra -Wpedantic -Werror` build passed. All five CTest suites passed;
HTTP tests use two provisioned synthetic identities and a disposable database.
Browser checks covered account recognition, create, edit (-$24.50 to -$32.10),
and reload persistence. JavaScript syntax check passed. The original user-unit template remains an example; the production installation
uses the separate system-unit template described below.


## Live deployment — November 6, 2026 (America/Toronto)

- URL: https://ttinker.net/budgy/ ; API prefix: https://ttinker.net/budgy/api/ .
- Host: root@47.254.94.170:22; strict trusted host record is in
  ~/.ssh/ttinker_compute_known_hosts on nekoarch. Existing ~/.ssh/id_ed25519 is used.
- Owner login: breun. A strong random initial password was generated and saved
  only in /root/budgy-management-initial-password (0600); never placed in Git,
  command arguments, or chat. Run deploy/set-owner-password.sh from nekoarch's
  terminal to choose a password with hidden confirmation. The remote helper
  replaces only breun's password hash, restarts the C++ service, and removes the
  obsolete initial password file. Close existing browser sessions before reuse.
- C++ service: budgy-management-system.service; dedicated nologin OS user:
  budgy-management. Existing budgy OS user/container environment was untouched.
- Release: /opt/budgy-management/releases/20261106-initial ; current symlink:
  /opt/budgy-management/current . Source, build and web assets are inside release.
- Private data: /var/lib/budgy-management (0700), budgy.db and accounts (0600).
  No pre-existing database was modified; this service started with a new database.
- Nginx: /etc/nginx/snippets/budgy-management.conf included only in the existing
  HTTPS virtual host; strips /budgy/ before forwarding to 127.0.0.1:18080.
  HTML assets and browser API calls use relative paths to retain that prefix.
  Prior site config: /etc/nginx/budgy-backups/ttinker.pre-budgy-20261106 .
- Daily SQLite online backup at 03:15 UTC plus up to 5-minute jitter (22:15 EST
  on the preceding evening, 23:15 during EDT), persistent across downtime.
  Snapshots in /var/lib/budgy-management/backups; snapshots older than 14 days
  are rotated. This is a same-host backup, not protection against VPS/disk loss.
  Copy snapshots to an independently secured destination when real data is used.
- Runtime application and credential hashing are C++. HTML/CSS and a small
  browser script implement the webpage. Shell/systemd/Nginx are deployment tools;
  Python is used only for temporary verification, not as an application backend.

Server verification: native GCC 13.3, SQLite 3.45.1, OpenSSL 3.0.13 and distro
Asio 1.28.1; strict warning build and all five CTest suites passed. Public HTTPS
checks covered 16 requests: anonymous denial, authenticated HTML/JS/CSS, identity,
CRUD, and data preservation across actual systemd restart. Synthetic transaction
was removed; live account's transaction list is empty. Public TLS validation passed;
original homepage hash was unchanged and existing site/API services stayed active.

Installing dependencies also installed/upgraded the matching SQLite runtime.
Ubuntu needrestart automatically restarted the existing grid and pomodoro APIs;
both returned active. It attempted and failed to start the Aliyun aegis agent.
Journal evidence showed the same agent failure already existed on November 4
Toronto time. The agent configuration was not changed. Other Aliyun units were
not altered. Compiler setup added cmake, libasio-dev, libsqlite3-dev and sqlite3.

### Operations (on the server)

```sh
systemctl status budgy-management-system --no-pager
journalctl -u budgy-management-system -n 50 --no-pager
systemctl restart budgy-management-system
systemctl start budgy-management-backup.service
systemctl list-timers budgy-management-backup.timer
```

Restore only while the C++ service is stopped. First take a fresh online backup,
select and integrity-check the intended snapshot, then use SQLite's `.restore`
into the application database as the service user. Restart and confirm the
owner-scoped API results. Do not replace a live DB by copying just its main file
while WAL/SHM files may exist. Snapshot restore replaces the whole database,
so preserve newer data first and obtain approval before restoring real data.

### Team integration still outstanding

These provisioned management accounts are not the team's Qt/React signup/login
system. Team auth needs a verified identity contract before it can safely use the
transaction API. Keep owner IDs stable and server-derived. Category CRUD/mapping,
goals/dashboard integration and instructor confirmation of C++17 remain separate
team tasks. The deployed service only manages the signed-in account's transactions.
No shared branch was merged or pushed.
