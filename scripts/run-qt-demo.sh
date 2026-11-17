#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$root/build/qt-sprint"
cd "$root/build/qt-sprint"
if command -v qmake6 >/dev/null 2>&1; then qt_qmake=qmake6; else qt_qmake=qmake; fi
"$qt_qmake" "$root/frontend-qt/Budgy/Budgy.pro"
make -j2
export BUDGY_API_BASE_URL="${BUDGY_API_BASE_URL:-https://ttinker.net/budgy-debug/}"
if [ -x "./Budgy.app/Contents/MacOS/Budgy" ]; then
    exec "./Budgy.app/Contents/MacOS/Budgy"
fi
exec ./Budgy
