#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# no-port-check: NereusSDR-original. Runs wavelog_live_check against a real Wavelog.
#
# Usage: run.sh [build folder] [cases of wavelog_live_check...]
#
# Starts Wavelog 3.2.6 and its database from images that are here already, on
# 127.0.0.1 only, sets it up with an invented user, runs the program, and takes
# down everything it made, also after a failure or Ctrl-C. README.md has the rest.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
build=${1:-$here/../../../build}
[ $# -gt 0 ] && shift
check=$build/tests/wavelog_live_check
address=${WLTEST_ADDRESS:-127.0.0.1}

fail() { echo "run.sh: $*" >&2; exit 2; }
[ "$address" = 127.0.0.1 ] || fail "only 127.0.0.1 is allowed, not $address"
[ -x "$check" ] || fail "no $check. Build it: cmake --build \"$build\" --target wavelog_live_check"
socket=$(docker context inspect --format '{{.Endpoints.docker.Host}}')
case $socket in unix://*) ;; *) fail "Docker has to run on this computer" ;; esac
export DOCKER_HOST=$socket
for image in ghcr.io/wavelog/wavelog:3.2.6 mariadb:11.8; do
    docker image inspect "$image" >/dev/null 2>&1 || fail "the image $image is not here, and nothing is downloaded"
done

export WLTEST_NAME=nereus-wltest-$$-$(openssl rand -hex 3)
WLTEST_ROOT=$(openssl rand -hex 16)
WLTEST_DB=$(openssl rand -hex 16)
export WLTEST_ROOT WLTEST_DB
user=op$(openssl rand -hex 4)
word=$(openssl rand -hex 12)
work=$(mktemp -d "${TMPDIR:-/tmp}/nereus-wltest.XXXXXX")
program=

# Names only what this run made. Every line may fail: it may not be there yet.
take_down() {
    local status=$?
    trap - EXIT INT TERM HUP
    [ -z "$program" ] || kill "$program" 2>/dev/null || true
    docker compose -f "$here/compose.yml" down --volumes --timeout 3 >/dev/null 2>&1 || true
    docker rm --force --volumes "$WLTEST_NAME-app" "$WLTEST_NAME-db" >/dev/null 2>&1 || true
    docker network rm "$WLTEST_NAME-net" >/dev/null 2>&1 || true
    docker volume rm "$WLTEST_NAME-data" >/dev/null 2>&1 || true
    rm -rf "$work"
    local left
    left=$(docker ps -aq --filter "name=$WLTEST_NAME"; docker network ls -q --filter "name=$WLTEST_NAME"
           docker volume ls -q --filter "name=$WLTEST_NAME")
    if [ -n "$left" ]; then
        echo "run.sh: something of $WLTEST_NAME is still there" >&2
        [ "$status" -ne 0 ] || status=3
    fi
    exit "$status"
}
trap take_down EXIT
trap 'exit 130' INT
trap 'exit 143' TERM HUP

echo "starting $WLTEST_NAME"
docker compose -f "$here/compose.yml" up --detach --wait --quiet-pull >"$work/up.log" 2>&1 || { cat "$work/up.log" >&2; exit 1; }
bound=$(docker port "$WLTEST_NAME-app" 80/tcp)
case $bound in 127.0.0.1:*[!0-9]*|*$'\n'*) fail "unexpected address $bound" ;; 127.0.0.1:*) ;; *) fail "unexpected address $bound" ;; esac
url=http://$bound

ask() { curl --silent --show-error --max-time 300 --noproxy '*' --cookie-jar "$work/jar" --cookie "$work/jar" "$@"; }
for _ in $(seq 60); do
    # The first answer only sets the language, in a cookie.
    ask --output "$work/start.html" "$url/install/index.php" 2>/dev/null && grep -q form_token "$work/start.html" && break
    sleep 1
done

# Wavelog's own installer, step by step as its page does it (install/run.php),
# without the last one, which downloads the list of countries.
token=$(sed -n 's/.*name="form_token" value="\([0-9a-f]*\)".*/\1/p' "$work/start.html" | head -1)
[ -n "$token" ] || fail "Wavelog's installer did not answer"
umask 077
form() { # Each value is letters, digits and what a form takes as it is.
    local prefix=$1 name
    while IFS='=' read -r name value; do printf '&%s' "$(printf "$prefix" "$name")=$value"; done <<VALUES
directory=
websiteurl=$url/
global_call_lookup=
log_threshold=1
db_hostname=db
db_name=wavelog
db_username=wavelog
db_password=$WLTEST_DB
firstname=Invented
lastname=Operator
dxcc=291
callsign=K1ABC
username=$user
userlocator=FN42AB
password=$word
cnfm_password=$word
city=Nowhere
timezone=151
user_email=nobody@example.com
userlanguage=english
VALUES
}
{ printf 'form_token=%s' "$token"; form '%s'; } >"$work/first"
ask --data "@$work/first" --output "$work/run.html" "$url/install/run.php"
installer=$(sed -n "s/.*_installer_token = '\([0-9a-f]*\)'.*/\1/p" "$work/run.html" | head -1)
[ -n "$installer" ] || fail "Wavelog's installer did not take the values"
for step in run_config_file run_database_file run_database_tables; do
    { printf '%s=1' "$step"; form 'data[%s]'; } >"$work/step"
    said=$(ask --header "X-Installer-Token: $installer" --data "@$work/step" "$url/install/ajax.php")
    [ "$said" = success ] || fail "the installer stopped at $step"
done
ask --output "$work/migrate" "$url/index.php/migrate"
grep -q '"status":"success"' "$work/migrate" || fail "Wavelog could not bring its database up to date"
ask --header "X-Installer-Token: $installer" --data run_installer_lock=1 --output /dev/null "$url/install/ajax.php"

mkdir "$work/home"
echo "running $(basename "$check")"
HOME=$work/home CFFIXED_USER_HOME=$work/home NEREUS_TEST_HOME=$work/home QT_QPA_PLATFORM=offscreen \
    WLTEST_URL=$url WLTEST_DATABASE=$WLTEST_NAME-db "$check" -maxwarnings 0 "$@" &
program=$!
status=0
wait "$program" || status=$?
program=
if [ "$status" -ne 0 ]; then
    echo "what Wavelog noted as errors:"
    docker exec "$WLTEST_NAME-app" sh -c 'grep -h ERROR application/logs/log-*.php | grep -v " during migration " | cut -c1-400 | tail -40' || true
fi
exit "$status"
