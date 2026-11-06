#!/bin/sh
# Run on nekoarch in a terminal. Password is entered on the server's hidden prompt.
set -eu
exec ssh -F /dev/null -t -p 22 \
    -i "$HOME/.ssh/id_ed25519" \
    -o IdentitiesOnly=yes -o IdentityAgent=none \
    -o PasswordAuthentication=no -o KbdInteractiveAuthentication=no \
    -o StrictHostKeyChecking=yes -o UpdateHostKeys=no \
    -o UserKnownHostsFile="$HOME/.ssh/ttinker_compute_known_hosts" \
    -o ClearAllForwardings=yes -o ControlMaster=no \
    root@47.254.94.170 \
    /opt/budgy-management/debug-current/source/backend/deploy/set-debug-password.sh breun
