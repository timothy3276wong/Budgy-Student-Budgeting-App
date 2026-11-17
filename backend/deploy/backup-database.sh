#!/bin/sh
set -eu
umask 077
data=/var/lib/budgy-management
mkdir -p "$data/backups"
backup="$data/backups/budgy-$(date -u +%Y%m%dT%H%M%SZ).db"
# SQLite's online backup API is used by the CLI; do not copy a live DB/WAL pair.
test ! -e "$backup"
sqlite3 "$data/budgy.db" ".timeout 5000" ".backup '$backup'"
test "$(sqlite3 "$backup" 'PRAGMA integrity_check;')" = ok
# Only snapshots generated in this private backup directory are rotated.
find "$data/backups" -maxdepth 1 -type f -name 'budgy-????????T??????Z.db' -mtime +14 -delete
printf 'Database snapshot completed and integrity checked.\n'
