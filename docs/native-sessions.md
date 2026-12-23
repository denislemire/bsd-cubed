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
  records the leader's start time and jail, and binds enrollment to the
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
