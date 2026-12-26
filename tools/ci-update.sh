#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Disposable FreeBSD CircleCI machines only. Signing stays off the builder.
set -eu
test "${CIRCLECI:-}" = true && test "$(id -u)" = 0 || exit 77
case "$MAJOR" in
15) suffix=579 ;;
16) suffix=583 ;;
*) exit 64 ;;
esac
pkg=/usr/local/sbin/pkg
test "$("$pkg" config ABI)" = "FreeBSD:$MAJOR:amd64"
base=https://pkg.bsd3.sh/FreeBSD:$MAJOR:amd64/gnome51/snapshots/311032b96f7d88d6cf53034e230da9fa0e76085e-$suffix
mkdir -p /usr/local/etc/pkg/repos /usr/local/etc/pkg/keys dist/update/All
key=/usr/local/etc/pkg/keys/bsd3.pub
fetch -o "$key" "$base/bsd3.pub"
test "$(sha256 -q "$key")" = cdddad39b11ec420acc7fec6d6d6056b84a2e9266005116abfea81a1957104b6
printf 'BSD3: { url: "%s", priority: 10, signature_type: "PUBKEY", pubkey: "%s" }\n' "$base" "$key" > /usr/local/etc/pkg/repos/BSD3.conf
printf 'FreeBSD-base: { enabled: no }\nFreeBSD-ports-kmods: { enabled: no }\n' > /usr/local/etc/pkg/repos/FreeBSD.conf
# Use latest for both ABIs, including RELEASE images defaulting to quarterly.
if [ "$MAJOR" = 15 ]; then
    sed -i '' -E 's,/(quarterly|[0-9]{4}Q[1-4])",/latest",g' /etc/pkg/FreeBSD.conf
fi
export ASSUME_ALWAYS_YES=yes
"$pkg" update -f
"$pkg" install -Uy git python312 pkgconf meson ninja gettext-tools bison
# Binary Rust on both builders is still 1.99.1. Keep the previous
# framework for the Rust targets until the package repositories catch up.
case " $TARGETS " in
    *" freebsd-airwave "*|*" bsd-cubed "*)
        "$pkg" install -Uy sudo
        export BSD3_PORTS_TEST_USER=bsd3test
        pw useradd "$BSD3_PORTS_TEST_USER" -m -s /bin/sh
        ;;
esac
revision=$(cat packaging/freebsd/gnome51/PORTS_REVISION)
case " $TARGETS " in
    *" glycin "*|*" loupe "*) revision=a8538d16cf9235f4b9d04c18356a8e73167810b3 ;;
esac
sh tools/ci-ports-tree.sh /usr/ports "$revision"
python3.12 tools/ci-update.py "$TARGETS"
