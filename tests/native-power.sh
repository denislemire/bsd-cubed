#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# FreeBSD root fixture. Use the invoking operator's existing group list.
set -eu
test "$(id -u)" = 0
test "$(id -u "$SUDO_USER")" != 0
id -Gn "$SUDO_USER" | tr ' ' '\n' | grep -qx operator
ulimit -c 0
dir=$(mktemp -d /tmp/bsd3-power.XXXXXX)
trap 'rm -rf "$dir"' EXIT
install -m 0555 mock-bsddd-power test-native-display "$dir/"
if [ -x ./test-native-gsm ]; then install -m 0555 test-native-gsm "$dir/"; fi
install -m 0444 tests/native-power.py "$dir/power.py"
sed '/<policy context="default">/a\
    <allow user="*"/>
' tests/dbus.conf > "$dir/test.conf"
chmod 755 "$dir"
cd "$dir"
for user in gdm nobody "$SUDO_USER"; do
    install -d -m 0700 -o "$user" "$user"
done
dbus-run-session --config-file=test.conf -- /usr/local/bin/python3.12 -I power.py
