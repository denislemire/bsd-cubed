# Native session tracking in bsddd

The private build of `bsddd` owns a registry of FreeBSD process reapers.
The session supervisor enrolls before launching Dinit. Clients can then
discover their login through the daemon's login1 interface or the experimental
`libbsd3-native-login.a` implementation of `bsd3/sd-login.h`.

## Run the experiment

On FreeBSD 16, use an ordinary account with the project build dependencies,
libseat headers, Dinit, dbus-run-session and Python 3.12 with dbus-python.

```sh
make test-native-registry
make native-reaper-probe
./native-reaper-probe
```

The first command creates a private bus and temporary service directories.
It runs two real Dinit trees with the same UID. The optional probe reads the
host process table and reports aggregate counts. It exits unsuccessfully if
no GNOME Shell is visible or any visible shell lacks a matching BSD³ reaper.
Only the diagnostic uses process names.

## Ownership and lifetime

* The lab owns `org.bsd3.NativeLab` on the test session bus. At
  `/org/freedesktop/login1`, `org.bsd3.NativeLab.Registry.Register(u)`
  takes a synthetic VT and returns a session ID and object path. The daemon
  obtains PID and UID from the original bus sender. It checks reaper ownership,
  watches the leader for exit, records its jail, and binds enrollment to the
  sender's unique connection. IDs last for one daemon lifetime.
* PID lookup follows up to 32 FreeBSD reaper links with UID and jail checks.
  A descendant can call `setsid()` or become a nested reaper. Environment
  variables alone grant no membership. The supervisor passes fresh session
  metadata to Dinit and removes any inherited ConsoleKit cookie.
* Only a member of the active session can take control. One connection owns
  control at a time. Losing it releases its leases. Losing the supervisor
  connection or detecting a dead leader removes the session. Losing the
  registry stops the supervised tree.
* `Snapshot(u)` returns the queried PID's session ID (empty when absent)
  and up to 32 records with ID, UID, VT, active flag and monotonic creation
  time in microseconds. The SDK reads one snapshot per operation. Callers
  own returned strings, vector elements and vectors and release them with
  `free()`. Errors are negative errno values.

## Limits and next trial

Self-registration lets a local reaper select a synthetic VT. This is unsafe
for system authorization. The experiment models one UID, local Wayland user
sessions on seat0 and a fixed active VT 10. The seatd adapter uses pipes for
input and DRM. VT switching, power operations and inhibitors are unsupported.
No lab target is installed or included in a package.

The next trial needs trusted enrollment from GDM or PAM, including greeter
and user roles, verified VT assignment, multiple UIDs and shared runtime
directory lifetime. Compare that registry with ConsoleKit in an isolated
boot environment before using it for device decisions. Verify PID reuse and
connection loss, real VT changes, revoke and resume, and session-aware
polkit and power policy. The installed session launchers and SDK still use
ConsoleKit.

## Validation on 2026-12-22

Built from the seatd trial at `63fafa8` plus the native registry changes
on FreeBSD 16-CURRENT amd64 with Clang 21.1.8. The initial build collided
with FreeBSD's `struct session` tag. The registry now uses
`struct native_session`. The private test covered same-UID isolation,
nested reapers, duplicate enrollment, controller loss, logout and daemon
loss. The read-only probe as `_bsddd` matched both visible GNOME Shell
processes on `bsd3-seatd-56-20261222`. The running desktop retained
ConsoleKit throughout.

## Trusted display trial, 22 December 2026

The subsequent `make native-trial` build selects a separate enrollment
protocol. The system daemon runs as `_bsddd` (829) and owns login1. It has
no self-registration method. A root GDM worker opens a dedicated connection
after PAM succeeds, verifies the selected VT descriptor with VT_GETINDEX,
checks the PAM runtime directory and pins the daemon owner. The worker
acquires FreeBSD reaper status before it forks the login. The daemon checks
the original sender's root credentials and live reaper identity. Root is
trusted to assert the account, role and VT. Any root reaper is inside that
trust boundary. This is an experimental local seat0 implementation.

The login UID must match the descendant process chain up to the root
worker. Nested user reapers are allowed. The daemon reads VT_GETACTIVE
through the seatd launcher's restricted descriptor, sends Active and State
property changes on transitions and delegates leases to the existing seatd
controller. The 250 ms poll is for notifications. Device acquisition checks
the current VT directly. The native SDK snapshot adds a greeter boolean at
the end of each row. The installed SDK and default build remain unchanged.

Tested source tree `7d264a33bead022b40a5738b1179b34c6df484ad` follows
`541815e`. FreeBSD 16-CURRENT amd64, Clang 21.1.8, local unsigned builds.
The private tests passed with `make test-native-registry`, `make test-seatd`
and `make check` (two credential cases skipped). To test the trusted path,
build `mock-bsddd-native` and `test-native-display` and run
`sudo /bin/sh tests/native-display.sh`. For the real GNOME Session class,
build `test-native-gsm GSM_SOURCE=/path/to/gnome-session-51.0` with the
patched tree configured under `out/` and pass `test-native-gsm` to the
script. This verified worker and client identities, registration refusal,
greeter and user roles, active changes across a simulated VT round trip,
and removal on disconnect. The test bypasses actual PAM and VT allocation.

The boot trial is a clone of `bsd3-seatd-56-20261222` named
`bsd3-native-20261222`. Only the clone received the following changes.

* Link GDM 51.2 and Mutter 51.2 with `libbsd3-display-login.a` as the
  static bsd3-login dependency. Use the BSD³ FreeBSD patches and apply
  `tests/native-trial/gdm.patch` followed by `tests/native-trial/gdm-return.patch`
  to the patched GDM tree with
  `src/native-display.h` on the include path. The greeter PAM session
  requires pam_xdg. Password logins already include it through login and
  system. The user wrapper clears the legacy cookie and idle override.
* Apply the GNOME 51 session patch to GNOME Session 51.0 and compile
  the current gnome49-system adapter with BSD3_NATIVE_TRUSTED. Apply
  `tests/native-trial/shell.patch` after the port patches for Shell 51.2.
  The Python generators required a build-local python3 link to python3.12.
  Removing an extra linker search path fixed Shell introspection selecting
  the wrong libgvc. Use the Meson DESTDIR outputs for installed runpaths.
* Start `bsd3-native-launch --reserve-ttyvb --foreground` from the existing
  seatd trial rc wrapper with procname set to bsddd-native. Disable the
  ConsoleKit D-Bus activation file in the clone. The package is still
  installed. The restricted read-only probe returned VT 10 before boot.

No native power, inhibition, idle or locked hints, GDM reauthentication
unlock or GDM session activation support is claimed. Polkit and third-party
ConsoleKit consumers may fail. PID reuse remains a risk on buses that omit
ProcessFD. Real login, VT revoke/resume, lock, logout and runtime cleanup
need hardware validation. Keep the seatd BE as the persistent default.

## First desktop login, 22 December 2026

On the first boot of the native BE at aa502b1 the greeter briefly drew
on VT 9. Five seconds later seatd lost the client. The registry was empty
while the worker, its system bus socket, reaper status and Shell survived.

FreeBSD adds the current boot time to the process start time when exporting
`ki_start`. A wall-clock adjustment can invalidate an exact timestamp
comparison. Changing that value in the private lab reproduced the loss.
The original boot did not log which identity check failed, so the precise
trigger remains uncertain.

Tree `e2a714f7346347a4dbc79a085fdd577855e7a996` uses EVFILT_PROC with
NOTE_EXIT, retaining the UID, jail, reaper and bus ownership checks.
The clock regression and trusted GNOME Session tests passed on FreeBSD
16 amd64 with Clang 21.1.8. Only bsddd-native was replaced in the trial
BE with the local unsigned build. After restarting bsddd and GDM the
maintainer confirmed a working desktop. The registry identified the two
Shell processes as greeter on VT 9 and user on VT 10. ConsoleKit had no
bus owner. PulseAudio still tried to load module-console-kit and logged a
failure. Audio, a fresh boot and full VT restoration need separate checks.

## Return to the greeter, 23 December

The root GDM worker handles the return after the session child exits.
It opens the configured initial VT, checks its device identity and reads
a native registry snapshot. A registered user on the target or an
unavailable registry blocks activation. VT_PROCESS requires a live
greeter. An empty VT_AUTO remains eligible for a fresh greeter. The
worker reads VT_GETACTIVE after the registry query and skips activation
if the departing VT is no longer foreground. This check and VT_ACTIVATE
are separate kernel operations. A concurrent switch can still race them.
The worker leaves the VT mode intact. ConfirmActive and UnlockActive
retain their original checks.

On FreeBSD 16-CURRENT amd64 with Clang 21.1.8, the GDM 51.2 trial build
reproduced the installed worker byte for byte after stripping and Meson
runpath cleanup. Relinked the worker with the native display library
from 6aaaa4d plus the return changes and replayed the GDM patch.
The SSH-signed private worker installed on bsd3-turnstile-20261223 has
SHA256 cb8fb7f71ba12d266f10bcf74643ecdd14ae149d93b2737d5a9eeae205b776a8.
The running greeter was left alone. This is a local trial and a GDM
package upgrade can replace it.

Passed make check-native-return, make test-native-registry, make test-seatd,
make check and the private-bus tests/native-display.sh. The VT test mocks
kernel calls.

The maintainer confirmed two successful logout and login cycles on the
laptop after installing the worker from 5b576f9. On the first logout,
seatd removed the VT 10 client and a new greeter acquired DRM on VT 9.
On the second, the existing greeter resumed its retained DRM lease on
VT 9 and reacquired input. Neither logout logged an activation denial.
The final login had one native user session and one Turnstile registration
on VT 10. GDM still reported ENOTTY when restoring terminal attributes.
