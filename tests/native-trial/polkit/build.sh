#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Run as a normal user from the BSD3 checkout with the port archive.
set -eu
umask 022
test "$(id -u)" != 0
archive=${1:?supply the polkit 128 distfile}
test "$(sha256 -q "$archive")" = 6edb06bf1448e49e428f9597a97af6a05d62146dd0b58f86eeaebcee3f5ecfaa
top=$PWD
trial=$top/tests/native-trial/polkit
work=$(mktemp -d /tmp/bsd3-polkit.XXXXXX)
echo "$work"
tar -xf "$archive" -C "$work"
cd "$work/polkit-128"
patch -s -p1 < "$trial/polkit-128.patch"
patch -s -p0 < "${PORTSDIR:-/usr/ports}/sysutils/polkit/files/patch-src_polkitbackend_meson.build"
mkdir -p bsd3/bsd3
cp "$top/src/native-login.c" "$top/src/native-registry.h" "$trial"/bsd3-subject.* bsd3/
cp "$top/include/bsd3/sd-login.h" bsd3/bsd3/
# Keep the private authority independent of host actions and override rules.
sed -i '' -e "s@\"/usr/local/share/polkit-1/@\"$work/empty/@g" \
    -e "s@\"/run/polkit-1/@\"$work/empty/@g" \
    src/polkitbackend/polkitbackendinteractiveauthority.c \
    src/polkitbackend/polkitbackendduktapeauthority.c
mkdir -p "$work/lab/share/polkit-1/actions" "$work/lab/share/polkit-1/rules.d" \
    "$work/lab/etc/polkit-1/actions" "$work/lab/etc/polkit-1/rules.d" \
    "$work/empty/actions" "$work/empty/rules.d"
install -m 0444 "$trial/trial.policy" "$work/lab/share/polkit-1/actions/"
if test -f /usr/local/share/polkit-1/actions/org.freebsd.airwave.policy; then
    cp /usr/local/share/polkit-1/actions/org.freebsd.airwave.policy "$work/lab/share/polkit-1/actions/"
fi
install -m 0444 "$trial/trial.rules" "$work/lab/share/polkit-1/rules.d/"
export CFLAGS="-I/usr/local/include" LDFLAGS="-L/usr/local/lib"
meson setup out --prefix="$work/lab" --libdir=lib -Dsession_tracking=bsd3 \
    -Dpam_include=system -Dpam_prefix=etc/pam.d -Dpolkitd_user=polkitd \
    -Dexamples=false -Dtests=false -Dintrospection=false -Dgtk_doc=false \
    -Dgettext=false -Dman=false
ninja -C out -j4 src/polkitbackend/polkitd src/programs/pkcheck
chmod 755 "$work"
