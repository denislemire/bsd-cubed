#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Root is required only to model GDM, the registry and separate UIDs.
set -eu
test "$(id -u)" = 0
ulimit -c 0
work=${1:?supply the build.sh work directory}
export PK_BUILD="$work/polkit-128/out/src"
test -x "$PK_BUILD/polkitbackend/polkitd"
dir=$(mktemp -d /tmp/bsd3-pk-check.XXXXXX)
trap 'rm -rf "$dir"' EXIT
install -m 0555 mock-bsddd-native test-native-display "$dir/"
install -m 0444 tests/native-trial/polkit/check.py "$dir/power.py"
sed '/<policy context="default">/a\
    <allow user="*"/>
' tests/dbus.conf > "$dir/test.conf"
chmod 755 "$dir"
cd "$dir"
for user in gdm nobody; do
    install -d -m 0700 -o "$user" "$user"
done
dbus-run-session --config-file=test.conf -- /bin/sh -eu <<'SCRIPT'
export DBUS_SYSTEM_BUS_ADDRESS="${DBUS_SESSION_BUS_ADDRESS:?}"
trap 'for f in pk.pid native.pid; do test ! -s "$f" || kill "$(cat "$f")" 2>/dev/null || :; done' EXIT
/usr/sbin/daemon -p "$PWD/native.pid" -u _bsddd "$PWD/mock-bsddd-native" --private-lab
gdbus wait --session --timeout 5 org.freedesktop.login1
/usr/sbin/daemon -p "$PWD/pk.pid" -u polkitd "$PK_BUILD/polkitbackend/polkitd"
gdbus wait --session --timeout 5 org.freedesktop.PolicyKit1
./test-native-display gdm "$PWD/gdm" power
/usr/sbin/daemon -u nobody /usr/local/bin/python3.12 -I "$PWD/power.py" outside
./test-native-display nobody "$PWD/nobody" power
gdbus call --session -d org.freedesktop.login1 -o /org/freedesktop/login1 \
    -m org.freedesktop.login1.Manager.ListSessions | grep -F '[]'
SCRIPT
