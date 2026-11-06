#!/bin/bash
set -euo pipefail
if [[ $EUID != 0 || $# != 1 || ! $1 =~ ^[a-zA-Z0-9_.@-]{1,64}$ ]]; then
    echo 'Usage (as root): set-password.sh USER' >&2
    exit 1
fi
read -rsp 'New Budgy password (12 to 512 characters): ' budgy_password
printf '\n'
read -rsp 'Repeat password: ' budgy_confirmation
printf '\n'
if [[ "$budgy_password" != "$budgy_confirmation" ]]; then
    echo 'Passwords did not match; nothing changed.' >&2
    exit 1
fi
printf '%s\n' "$budgy_password" | runuser -u budgy-management -- \
    /opt/budgy-management/current/build/budgy_management --set-password \
    /var/lib/budgy-management/accounts "$1"
unset budgy_password budgy_confirmation
systemctl restart budgy-management-system.service
# The initial generated password is obsolete after owner password replacement.
if [[ "$1" == breun ]]; then rm -f /root/budgy-management-initial-password; fi
echo 'Password updated and service restarted.'
