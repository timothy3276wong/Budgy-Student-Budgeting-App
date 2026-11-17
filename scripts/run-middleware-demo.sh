#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$root/build/middleware-demo"
cd "$root/build/middleware-demo"
if command -v qmake6 >/dev/null 2>&1; then qt_qmake=qmake6; else qt_qmake=qmake; fi
"$qt_qmake" "$root/demos/middleware/MiddlewareDemo.pro"
make -j2
if [ -x "./BudgyMiddlewareDemo.app/Contents/MacOS/BudgyMiddlewareDemo" ]; then
    exec "./BudgyMiddlewareDemo.app/Contents/MacOS/BudgyMiddlewareDemo" "$@"
fi
exec ./BudgyMiddlewareDemo "$@"
