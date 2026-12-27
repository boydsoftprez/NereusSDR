#!/bin/bash
# no-port-check: NereusSDR-original packaging check.
# Usage: check-sql-driver.sh PACKAGE.deb
# The station logbook needs Qt's SQLite driver. It is a plugin in its own
# Debian package, so a missing dependency shows only when the Core starts.
set -euo pipefail
deps=$(dpkg-deb --field "${1:?package path required}" Depends)
drivers=$(tr -s ',|' '\n' <<< "$deps" | sed -E 's/^ *([^ ]*).*/\1/' \
    | grep -E '^libqt6sql6-' | sort -u || true)
if [ "$drivers" != libqt6sql6-sqlite ]; then
    echo "Package must depend on Qt's SQLite driver and no other database driver; found: ${drivers:-none}" >&2
    exit 1
fi
