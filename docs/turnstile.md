# Turnstile login trial

The standalone sysutils/turnstile port uses Chimera Turnstile 0.1.11
(75f2b1c4c9e88a674edaa6f95b483a6656b960ba) with the OpenPAM and socket
changes in files/patch-freebsd. The custom backend starts Dinit 0.19.4
with a private control socket under /var/run/turnstiled/UID/srv.PID.
The boot service is an empty internal target for lifecycle testing.
It starts no desktop apps. Each graphical login still has its own Dinit,
bus and BSD³ reaper. FreeBSD pam_xdg owns the runtime directory.

Turnstile's session files are diagnostic only. It does not infer a FreeBSD
VT from a PID. Keep controller authorization, VT checks, session identity
and device leases in bsddd and seatd. No Polkit grants apply to the new
manager. Only root may connect to the enrollment socket.

See the [session diagram](architecture.md) and [fingerprint login notes](fingerprint.md)
when enrolling a second graphical login method.

## Offline regression

Use a disposable mounted FreeBSD root with the package and Dinit installed,
no running Turnstile, and an ordinary account in that root. From the checkout
set M to its mountpoint and U to the test account name. The test policy must
be new. Run these commands only against the offline root.

```sh
test -n "$M" && test "$M" != / || exit 1
cc -std=c11 -Wall -Wextra -Werror tests/turnstile-login.c -lpam -o "$M/tmp/ts-login"
echo 'session required /usr/local/lib/pam_turnstile.so' > "$M/usr/local/etc/pam.d/turnstile-test"
timeout 35 python3.12 tests/turnstile.py "$M" "$U"
unlink "$M/usr/local/etc/pam.d/turnstile-test"
unlink "$M/tmp/ts-login"
```

The first build failed on Linux PAM headers and resource limits. The first
overlap test mistook a stale control socket for a ready daemon. The test now
waits for a new socket and checks service state after the first client dies.
On FreeBSD 16-CURRENT amd64 with Clang 21.1.8 and ports 41ab24aa8185,
two runs passed against the private signed package. The ports build used
installed dependencies and NO_DEPENDS=yes. Stage, check-plist, stage-qa,
dynamic linking and package dependency and checksum checks passed.
The compiler warned about upstream readdir_r.

## Desktop trial

In a clone only, enable turnstiled in rc.conf and append the following
session line to /usr/local/etc/pam.d/bsd3-gdm-password after the login
include. Leave the greeter, console, SSH and system stacks unchanged.

```
session optional /usr/local/lib/pam_turnstile.so
```

After signing in, check service turnstiled status and inspect
/var/run/turnstiled/sessions. Run the following as the desktop user.

```sh
/usr/local/sbin/dinitctl --socket-path /var/run/turnstiled/$(id -u)/srv.*/control is-started boot
```

The PAM module is optional, so a working desktop alone proves nothing
about Turnstile. Check lock and unlock, switch to a console and back,
then log out and confirm the user's control socket disappears. A fresh
login should start a new manager. The trial does not test SSH enrollment,
lingering, a shared bus or desktop services under the shared manager.

## Laptop observations, 23 December 2026

On FreeBSD 16-CURRENT amd64 the private signed package enrolled a
Wayland login on VT 10 through bsd3-gdm-password. The greeter, SSH and
text consoles remained outside the Turnstile PAM stack. The native
registry associated GNOME Shell with the desktop and assigned no
graphical session to the shared Dinit process.

The first logout removed the Turnstile records and both user Dinit
processes. GDM failed to return to an existing greeter. The worker fix
is in [the separate seatd and native session trial](https://github.com/denislemire/bsd-cubed/pull/57).
Two further logout and login cycles succeeded. The shared manager
survived suspend and resume. After a reboot Turnstile enrolled a fresh
GDM login. The two simultaneous logins were tested in the offline PAM
fixture only. No applications have moved to the shared manager.
