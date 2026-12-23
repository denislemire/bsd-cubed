#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
set -eu
export DBUS_SYSTEM_BUS_ADDRESS="${DBUS_SESSION_BUS_ADDRESS:?private bus required}"
socket=${DBUS_SYSTEM_BUS_ADDRESS%%,*}
case "$socket" in unix:path=/*) socket=${socket#unix:path=} ;; *) exit 1 ;; esac
./mock-ck &
ck=$!
daemon=
cleanup() {
    if [ -n "$daemon" ]; then
        kill "$daemon" 2>/dev/null || :
        wait "$daemon" || :
    fi
    kill "$ck" 2>/dev/null || :
    wait "$ck" || :
}
trap cleanup EXIT
gdbus wait --system --timeout 5 org.freedesktop.ConsoleKit
env LD_PRELOAD="$PWD/hardening-preload.so" \
    BSD3_REDIRECT_SYSTEM_BUS_FROM="$(./system-bus-path)" \
    BSD3_REDIRECT_SYSTEM_BUS_TO="$socket" LIBSEAT_BACKEND=logind SEATD_SOCK=/invalid \
    ./mock-bsddd-seatd --foreground &
daemon=$!
gdbus wait --system --timeout 5 org.freedesktop.login1
BSD3_TEST_SEATD=1 ./test-login -p /bsd3/seatd
