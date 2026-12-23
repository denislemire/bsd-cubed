#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Generate the lab rc script from the stock port template. Never edit host rc.
set -eu
launcher=/usr/local/libexec/bsd3-seatd-launch
case "${1-}" in
    --reserve-ttyvb) launcher="$launcher --reserve-ttyvb" ;;
    "") ;;
    *) exit 64 ;;
esac
sed -e 's|%%PREFIX%%|/usr/local|g' \
    -e 's/%%BSDDD_UID%%/829/g' -e 's/%%BSDDD_GID%%/829/g' \
    -e 's/^# REQUIRE: dbus$/# REQUIRE: dbus seatd/' \
    -e 's|^procname=.*|procname=/usr/local/libexec/bsddd-seatd|' \
    -e 's/-T bsddd -u _bsddd /-T bsddd-seatd -s notice /' \
    -e "s|-- \${procname} --foreground|-- $launcher --foreground|" \
    packaging/freebsd/bsd-cubed/files/bsddd.in
