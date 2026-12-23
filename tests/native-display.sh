#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Run as root on FreeBSD after building both test binaries as an ordinary user.
set -eu
test "$(id -u)" = 0
ulimit -c 0
dir=$(mktemp -d /tmp/bsd3-display.XXXXXX)
trap 'rm -rf "$dir"' EXIT
install -m 0555 mock-bsddd-native "$dir/"
install -m 0555 "${1:-test-native-display}" "$dir/test-native-display"
sed '/<policy context="default">/a\
    <allow user="*"/>
' tests/dbus.conf > "$dir/test.conf"
chmod 755 "$dir"
cd "$dir"
for user in gdm nobody; do
    install -d -m 0700 -o "$user" "$user"
done
dbus-run-session --config-file=test.conf -- /bin/sh -eu <<'SCRIPT'
daemon=$(pwd)/mock-bsddd-native
/usr/sbin/daemon -p "$PWD/pid" -u _bsddd "$daemon" --private-lab
trap 'test ! -s pid || kill "$(cat pid)"' EXIT
gdbus wait --session --timeout 5 org.freedesktop.login1
./test-native-display gdm "$PWD/gdm" start
./test-native-display nobody "$PWD/nobody" start
gdbus call --session -d org.freedesktop.login1 -o /org/freedesktop/login1 \
    -m org.freedesktop.login1.Manager.ListSessions | grep -F '[]'
echo "PASS trusted enrollment, unprivileged refusal, greeter, user and logout"
SCRIPT
