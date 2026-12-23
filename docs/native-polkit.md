# Native Polkit session tracking trial

## Why build this

seatd controls devices. It does not tell Polkit whether the process
asking to join a network belongs to the active desktop. In the native
boot trial the stock Polkit build looked for ConsoleKit and Airwave
status stopped working. The temporary Airwave read rule only addressed
that one call.

The experiment uses bsddd as the source of login membership and VT
activity for both device control and policy decisions. Polkit still
evaluates policy and manages authentication agents. Two processes with
the same UID can have different access. No UID-to-display fallback is
allowed. Removing ConsoleKit is optional for a systemd-free desktop.
Keeping ConsoleKit with seatd is the working baseline.

This design costs a new Polkit backend and continued maintenance of the
GNOME integration. It has no measured performance or battery advantage.
Keep the baseline unless native tracking proves reliable across login,
locking, VT changes, sleep, logout, agent recovery and daemon failures.

## Boundary

The trusted registry adds a read-only SessionForBusName method on
org.bsd3.DisplayRegistry. Input is a unique system bus name. The result
is a session ID and UID. The existing credential lookup and worker
membership checks reject missing connections, greeters and processes
outside a registered user login. Polkit checks the bus UID against the
result. For Unix process subjects it checks process existence on both
sides of the lookup and compares the subject UID with the session owner.
No caller receives control or an authorization token from this method.

The Polkit 128 patch adds a bsd3 Meson selection. It reuses upstream
session code inside the LGPL dependency and links a private copy of
the BSD³ native login client. It does not publish a libsystemd interface.
The monitor subscribes to login1 session and activity signals and bus
owner changes. Decisions read the specific session's activity. Only
a positive active result counts. The JavaScript rule engine also receives
the session and seat.

## FreeBSD trial, 22 December 2026

The trial uses FreeBSD 16-CURRENT amd64, Clang 21.1.8 and the Polkit 128
distfile from FreeBSD ports at
`41ab24aa81850ae7cbac6fa11d7b43a73c40546d`. The build script verifies
the distfile digest and applies the port's backend install path patch.
The two ConsoleKit patches target the unused backend. All paths below
are relative to the BSD³ checkout.

```sh
make mock-bsddd-native test-native-display
sh tests/native-trial/polkit/build.sh /path/to/polkit-org-polkit-128_GH0.tar.gz
# Pass the work directory printed on the first line.
sudo /bin/sh tests/native-trial/polkit/check.sh /tmp/bsd3-polkit.XXXXXX
```

Use the temporary build only for the private test. Its paths isolate
the authority from the host rules. An initial restrictive umask prevented
the unprivileged daemon from reading the build and test policy. The script
sets the build umask and installs readable fixtures explicitly.

The real Polkit daemon ran as polkitd on a private bus with the trusted
registry, mock seatd and simulated VT changes. The checks covered a
foreground login, loss and return of activity, a greeter, a different
process with the same UID outside the login, unknown bus names and agent
registration for the caller's own and foreign sessions. Both bus and Unix
process subjects were exercised. With Airwave installed, the harness also
checks its unmodified read and connect policy defaults without requesting
a network operation. No desktop daemon was replaced.

## Open work

* Test interactive PAM challenges, revocation of cached grants, logout
  and registry restarts with long-lived clients. A stale ID after a
  daemon restart must never identify a new agent. Review PID reuse on
  buses without process descriptors. Registration alone does not prove
  an interactive prompt works.
* Test live policy in a disposable boot environment with recovery access,
  remove the temporary Airwave rule there and verify the ordinary policy.
  Keep the installed Polkit and the daily boot selection unchanged until then.
* PackageKit 1.4.0_3 directly asks ConsoleKit for the caller's session.
  AccountsService 26.27.3_1 links libconsolekit in its client library.
  PulseAudio 17.0_8 loads module-console-kit to track per-user sessions.
  Test a replacement for each required behavior before dropping the
  corresponding ports dependencies. The BSD³ default build also depends
  on ConsoleKit.
