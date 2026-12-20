#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
set -eu
export PATH=/usr/local/sbin:/usr/local/bin:/sbin:/bin:/usr/sbin:/usr/bin
[ "${CIRCLECI:-}" = true ] && [ "$(uname -s)" = FreeBSD ] && [ "$(id -u)" -eq 0 ] || exit 77

repo=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$repo"
out="$repo/dist/gnome51"
mkdir -p "$out"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

pkg install -y git
revision=$(cat packaging/freebsd/gnome51/PORTS_REVISION)
ports_root=${BSD3_CI_PORTS_ROOT:-"$work/ports"}
sh tools/ci-ports-tree.sh "$ports_root" "$revision"
# Build dependencies come from the VM's configured FreeBSD package repository.
pkg install -y pkgconf meson ninja libinotify python312 gettext-tools gettext-runtime \
    glib glib-bootstrap gobject-introspection gobject-introspection-bootstrap dbus spidermonkey140 libffi readline cairo \
    libX11 libXext fontconfig freetype2 harfbuzz fribidi gtk4 libadwaita desktop-file-utils
{
    freebsd-version -kru
    cc --version
    git -c safe.directory="$repo" rev-parse HEAD
    printf 'ports=%s\n' "$revision"
    printf 'gnome-build-meta=%s\n' db69d872ba90a7bb96b53bbcc8a88ea8e9c6c9f0
    pkg query '%n %v' | sort
} >"$out/provenance.txt"

mkdir -p "$work/distfiles" "$out/packages/All"
set -- dist/packages/All/bsd-cubed-*.pkg
[ "$#" -eq 1 ] && [ -f "$1" ]
pkg add -f "$1"
cp "$1" "$out/packages/All/"
cp dist/consolekit/packages/All/consolekit2-*.pkg dist/user-session/packages/All/dinit-*.pkg "$out/packages/All/"
cp -R packaging/freebsd/bsd-cubed "$ports_root/sysutils/bsd-cubed"
cp -R packaging/freebsd/dinit "$ports_root/sysutils/dinit"
cp -R packaging/freebsd/gnome-qr51 "$ports_root/graphics/gnome-qr"

if [ ! -d "$ports_root/graphics/glycin" ]; then
    cp -R packaging/freebsd/glycin51 "$ports_root/graphics/glycin"
fi

if [ ! -d "$ports_root/graphics/loupe" ]; then
    cp -R packaging/freebsd/loupe51 "$ports_root/graphics/loupe"
fi

mkdir "$work/repos"
printf 'gnome51: { url: "file://%s", enabled: yes }\n' "$out/packages" >"$work/repos/gnome51.conf"
for origin in devel/glib20 devel/dconf x11-toolkits/gtk40 textproc/ibus x11-toolkits/libadwaita devel/glibmm26 x11-toolkits/pangomm24 x11-toolkits/gtkmm40 sysutils/accountsservice \
    devel/gsettings-desktop-schemas x11-themes/gnome-backgrounds \
    deskutils/gnome-font-viewer x11/tecla lang/gjs devel/libpeas graphics/gnome-qr x11/gnome-desktop sysutils/gnome-settings-daemon \
    devel/libsoup3 net/libcloudproviders security/libsecret security/gcr security/gnome-keyring textproc/yelp-xsl x11/zenity \
    net/gnome-online-accounts filesystems/gvfs databases/evolution-data-server net-im/folks sysutils/gnome-control-center deskutils/baobab math/gnome-calculator \
    x11-themes/adwaita-icon-theme deskutils/gnome-weather deskutils/gnome-clocks deskutils/gnome-calendar \
    archivers/gnome-autoar mail/evolution devel/tinysparql sysutils/localsearch graphics/glycin graphics/loupe deskutils/gnome-contacts x11-fm/nautilus graphics/papers x11-fm/sushi accessibility/at-spi2-core accessibility/orca x11/yelp x11-toolkits/libshumate deskutils/gnome-maps \
    sysutils/gnome-system-monitor x11/gnome-console deskutils/gnome-characters \
    editors/gnome-text-editor misc/gnome-user-docs x11/xdg-desktop-portal-gnome x11-wm/mutter x11/gnome-shell x11/gnome-shell-extensions x11/gnome-session www/webkit2-gtk www/epiphany deskutils/xdg-desktop-portal deskutils/gmarkdown x11/gdm; do
    name=${origin##*/}
    port="$work/overlay/$origin"
    mkdir -p "${port%/*}"
    case "$origin" in
        deskutils/gmarkdown|deskutils/xdg-desktop-portal) recipe="$repo/packaging/freebsd/$name" ;;
        *) recipe="$repo/packaging/freebsd/${name}51" ;;
    esac
    if [ -f "$recipe/port.patch" ]; then
        cp -R "$ports_root/$origin" "$port"
        patch -s -d "$port" -p1 <"$recipe/port.patch"
    else
        cp -R "$recipe" "$port"
    fi
    make -C "$port" PORTSDIR="$ports_root" DEPENDS_SHOW_FLAVOR=yes \
        build-depends-list run-depends-list >"$work/dependencies"
    sort -u "$work/dependencies" >"$work/origins"
    while IFS= read -r dependency; do
        case "$dependency" in "$ports_root"/*) ;; *) exit 1 ;; esac
        case "${dependency#"$ports_root"/}" in
            www/webkit2-gtk@60) continue ;;
            devel/glib20|devel/dconf|devel/glibmm26|x11-toolkits/pangomm24|x11-toolkits/gtkmm40|x11-toolkits/gtk40|x11-toolkits/libadwaita|sysutils/accountsservice|sysutils/gnome-settings-daemon|x11/tecla) continue ;;
            devel/libsoup3|net/libcloudproviders|textproc/ibus|security/libsecret|security/gcr|security/gnome-keyring|textproc/yelp-xsl|x11/zenity|graphics/glycin|x11-fm/nautilus) continue ;;
            archivers/gnome-autoar|devel/libpeas|filesystems/gvfs|devel/tinysparql|databases/evolution-data-server|net-im/folks|net/gnome-online-accounts|accessibility/at-spi2-core|x11-toolkits/libshumate) continue ;;
            sysutils/bsd-cubed|graphics/gnome-qr|x11/gnome-desktop|lang/gjs|devel/gsettings-desktop-schemas|x11-wm/mutter|x11/gnome-shell|x11/gnome-session) continue ;;
        esac
        case "$dependency" in
            *@*) make -C "${dependency%@*}" PORTSDIR="$ports_root" FLAVOR="${dependency##*@}" -V PKGBASE ;;
            *) make -C "$dependency" PORTSDIR="$ports_root" -V PKGBASE ;;
        esac
    done <"$work/origins" >"$work/pkg-names"
    xargs pkg install -yA <"$work/pkg-names"
    # WebKit can compile silently for longer than the executor output timeout.
    echo "Building $origin"
    (while sleep 60; do echo "Building $origin: $(tail -c 12000 "$out/$name-build.log" | tail -1 | cut -c1-120)"; done) &
    progress=$!
    make -C "$port" PORTSDIR="$ports_root" BATCH=yes DEVELOPER=yes \
        BSD3_SERIES="$repo/packaging/freebsd/gnome51" BSD3_SOURCE="$repo/src" \
        DISTDIR="$work/distfiles" WRKDIRPREFIX="$work/build" \
        PACKAGES="$out/packages" MAKE_JOBS_NUMBER=3 \
        stage check-plist stage-qa package >"$out/$name-build.log" 2>&1 || {
        kill "$progress" 2>/dev/null || :
        tail -100 "$out/$name-build.log"
        exit 1
    }
    kill "$progress" 2>/dev/null || :
    wait "$progress" 2>/dev/null || :
    if grep '^Error:' "$out/$name-build.log"; then exit 1; fi
    if [ "$name" = gdm ]; then
        src=$(make -C "$port" PORTSDIR="$ports_root" WRKDIRPREFIX="$work/build" -V WRKSRC)
        python3.12 tests/test-gdm51-graphics.py "$src/daemon/gdm-local-display-factory.c"
    fi
    if [ "$name" = gmarkdown ]; then
        make -C "$port" PORTSDIR="$ports_root" BATCH=yes DEVELOPER=yes \
            DISTDIR="$work/distfiles" WRKDIRPREFIX="$work/build" test
    fi
    pkgname=$(make -C "$port" PORTSDIR="$ports_root" -V PKGNAME)
    pkg repo "$out/packages"
    pkg -R "$work/repos" update -f -r gnome51
    # Only the disposable builder needs the new Mutter before Shell can be built.
    if [ "$name" = mutter ] && pkg info -e 'gnome-shell<51'; then
        pkg add -f "$out/packages/All/$pkgname.pkg"
    else
        pkg -R "$work/repos" install -Uy -r gnome51 "$pkgname"
    fi
    pkgbase=$(make -C "$port" PORTSDIR="$ports_root" -V PKGBASE)
    [ "$(pkg query '%n-%v' "$pkgbase")" = "$pkgname" ]
    if [ "$name" != gsettings-desktop-schemas ]; then
        make -C "$port" PORTSDIR="$ports_root" WRKDIRPREFIX="$work/build" NOCLEANDEPENDS=yes clean
    fi
done

# All desktop providers have been built and installed on this executor.
desktop="$work/overlay/x11/bsd3-gnome51-desktop"
cp -R packaging/freebsd/bsd3-gnome51-desktop "$desktop"
make -C "$desktop" PORTSDIR="$ports_root" BATCH=yes DEVELOPER=yes \
    WRKDIRPREFIX="$work/build" PACKAGES="$out/packages" stage check-plist stage-qa package
pkg repo "$out/packages"
pkg -R "$work/repos" update -fr gnome51
pkg -R "$work/repos" install -Uy -r gnome51 bsd3-gnome51-desktop
pkg check -d bsd3-gnome51-desktop

# Smoke-test the exact staged schema tree and the newly packaged GJS runtime.
schema_port="$work/overlay/devel/gsettings-desktop-schemas"
schema_stage=$(make -C "$schema_port" PORTSDIR="$ports_root" \
    WRKDIRPREFIX="$work/build" -V STAGEDIR)
schema_prefix=$(make -C "$schema_port" PORTSDIR="$ports_root" -V PREFIX)
glib-compile-schemas --strict --dry-run "$schema_stage$schema_prefix/share/glib-2.0/schemas"
[ "$(gjs -c 'print(imports.system.version)')" = 19002 ]
gjs -c 'if (typeof imports.gi.GLib.get_monotonic_time() !== "number") imports.system.exit(1)'

pkg install -y wayland-utils
mkdir "$work/runtime"
cc tests/native-window.c -o "$work/runtime/native-window" $(pkg-config --cflags --libs gtk+-3.0)
cp tests/native-shell49.py "$work/runtime/check-shell.py"
# Keep the packages and build inputs private to the controller.
runtime=$(mktemp -d)
cp "$work/runtime/"* "$runtime/"
chown -R circleci "$runtime"
status=0
(cd "$runtime" && sudo -H -u circleci /usr/bin/env -i HOME=/home/circleci PATH="$PATH" \
    timeout -k 5 90 dbus-run-session -- python3.12 ./check-shell.py ./native-window 51.2) || status=$?
if [ -d "$runtime/dist/shell51" ]; then cp -R "$runtime/dist/shell51" "$out/runtime"; fi
rm -rf "$runtime"
[ "$status" -eq 0 ]

(cd "$out/packages/All" && sha256 -r ./*.pkg) >"$out/SHA256SUMS"
mv "$work/distfiles" "$out/sources"
cp dist/consolekit/consolekit2-bsd3-*.tar.gz dist/user-session/dinit-*.tar.gz dist/bsd-cubed-*.tar.gz "$out/sources/"
git -c safe.directory="$repo" archive --format=tar.gz --output="$out/sources/bsd-cubed-recipes.tar.gz" HEAD
