# Ports overlay

`packaging/freebsd/bsd-cubed` is a `sysutils/bsd-cubed`-shaped overlay: plist,
BSD-2-Clause, native make, GLib/pkgconf, ConsoleKit, `test` target, no systemd.
Install leaves the rc service off.

The bridge port builds `0.2.0.a3_10` from this checkout using
`BSD3_USERSESSION=yes sh tools/ci-port.sh`. Its checksums describe the
local snapshot. It requires ConsoleKit 2.0.0_6 or newer. The service uses
the dedicated `_bsddd` user and group (private overlay ID 829).
The base port includes `bin/bsd3ctl` and `bsd3ctl(1)` with or without
USERSESSION. Review account conflicts before upgrading. See [STATUS.md](STATUS.md)
and the [package catalog](PACKAGES.md).

Airwave, WireGuard and OmniBook hotkeys are independent port directories
under `packaging/freebsd`. Each has a test target and a package manifest.
See the [handbook](https://bsd3.sh/handbook/#airwave) for setup.
The [local upgrade record](STATUS.md#local-bridge-upgrade-13-december)
distinguishes the installed package from the process currently managing
devices. Check the installed version and live owner separately.

```sh
/usr/local/sbin/pkg query '%n-%v %q locked=%k' bsd-cubed
bsd3ctl status
bsd3ctl doctor
```

The older CI bootstrap below can accept an older ConsoleKit than the
current bridge requires. Build the current overlay first.

`tools/ci-user-session.sh` installs pinned `consolekit2-2.0.0_5` only when
the installed package is older. Set `BSD3_CI_PKG_URL` to the https URL of
that `.pkg`. There is no default. An unset variable is an error when a
download is still required. A `consolekit2` package this job already built
at 2.0.0_5 or newer is installed first, and a download is checked with
SHA256 before `pkg add`. Optional `BSD3_CI_DNS` is the resolver address
for that URL's host. Keep both in the executor environment. Both GNOME CI jobs build this dependency before running the session checks.

On a disposable FreeBSD box:

```sh
sh tools/ci-freebsd.sh
```

That snapshots source, then `makesum` / `stage` / `test` / `check-plist` /
`stage-qa` / `package`. I publish GitHub prereleases from those bits and
install the downloaded `.pkg` on the laptop, with a boot environment I can
fall back to. A tree sitting in `/usr/obj` is not a release.
