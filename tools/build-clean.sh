#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Invoked only by build-matrix.py on disposable, unconfigured root SSH hosts.
set -eu
export PATH=/usr/local/sbin:/usr/local/bin:/sbin:/bin:/usr/sbin:/usr/bin
export ASSUME_ALWAYS_YES=yes BSD3_REVISION="$3" BSD3_PORTS_TEST_USER=bsd3builder
test "$(id -u)" = 0 && test "$(uname -s)" = FreeBSD && test ! -e /usr/ports/.git || exit 77
test "$(uname -r | cut -d. -f1)" = "$1" && test "$(uname -p)" = "$2" || exit 64
mkdir -p /usr/local/etc/pkg/repos dist/update/All
cat >/usr/local/etc/pkg/repos/FreeBSD.conf <<'REPOS'
FreeBSD-ports: { url: "pkg+https://pkg.FreeBSD.org/${ABI}/latest" }
FreeBSD-base: { enabled: no }
FreeBSD-ports-kmods: { enabled: no }
REPOS
pkg=/usr/local/sbin/pkg
test -x "$pkg" || /usr/sbin/pkg bootstrap -y
test "$("$pkg" config ABI)" = "FreeBSD:$1:$2"
"$pkg" update -f
"$pkg" install -Uy git python312 pkgconf meson ninja gettext-tools bison sudo automake
pw useradd "$BSD3_PORTS_TEST_USER" -m
sh tools/ci-ports-tree.sh /usr/ports "$(cat packaging/freebsd/gnome51/PORTS_REVISION)"
if ! "$pkg" info -e 'automake>=1.20'; then
    mkdir -p /root/toolchain/All
    make -C /usr/ports/devel/automake BATCH=yes USE_PACKAGE_DEPENDS_ONLY=yes \
        PACKAGES=/root/toolchain stage check-plist stage-qa package
    "$pkg" add -Af /root/toolchain/All/automake-*.pkg
    "$pkg" lock -qy automake
fi
# The December snapshots still provide Rust 1.99. The only difference
# in cargo.mk at the earlier pin is the minimum compiler version.
if "$pkg" rquery -U '%v' rust | grep -q '^1\.99\.'; then
    origin=https://raw.githubusercontent.com/freebsd/freebsd-ports
    fetch -o /root/cargo.mk "$origin/a8538d16cf9235f4b9d04c18356a8e73167810b3/Mk/Uses/cargo.mk"
    test "$(sha256 -q /root/cargo.mk)" = f85a1504ca1be563b31d6975b13edc4b4b54033374b051731d0e8e86d6c32d24
    install -m 644 /root/cargo.mk /usr/ports/Mk/Uses/cargo.mk
fi
python3.12 tools/ci-update.py --all
(cd dist/update && sha256 -r All/*.pkg >SHA256SUMS)
