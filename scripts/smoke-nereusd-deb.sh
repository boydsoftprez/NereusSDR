#!/usr/bin/env bash
# no-port-check: NereusSDR-original packaging test.
# 2026-12-21 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
# Usage: scripts/smoke-nereusd-deb.sh LOCAL_RUNTIME_IMAGE PACKAGE.deb
# Use a matching Debian image with the Core's runtime libraries installed.
# A successful --build-info does not exercise model construction or startup.
set -euo pipefail
if [[ $# != 2 || ! -s "$2" ]]; then
    echo "Usage: $0 LOCAL_RUNTIME_IMAGE PACKAGE.deb" >&2
    exit 2
fi

# Stream the package into an isolated disposable container. No station
# settings, devices or host paths are mounted and no radio is reachable.
docker run --rm -i --pull=never --network none --entrypoint /bin/bash "$1" -c '
set -euo pipefail
ulimit -c 0
work=$(mktemp -d)
cd "$work"
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_CACHE_HOME="$work/cache" XDG_RUNTIME_DIR="$work/run"
mkdir -m700 "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR"
cat > core.deb
test "$(dpkg-deb -f core.deb Package)" = nereusd
test "$(dpkg-deb -f core.deb Architecture)" = "$(dpkg --print-architecture)"
dpkg-deb -x core.deb pkg
bin="$work/pkg/usr/bin/nereusd"
ldd "$bin" > dependencies
grep -F "libNereusCore.so => $work/pkg/" dependencies
if grep -F "not found" dependencies; then exit 1; fi
"$bin" --build-info
# Wait for a sustained run. A normal timeout sends TERM then returns 124.
# Any early exit, crash or forced kill fails the test.
status=0
timeout -k 5 8 "$bin" --profile bench --config "$work/offline.conf" > startup.log 2>&1 || status=$?
if [[ $status != 124 ]] || ! grep -F "nereusd started" startup.log; then
    echo "Core failed the offline startup check (exit $status)" >&2
    tail -15 startup.log >&2
    exit 1
fi
' < "$2"
