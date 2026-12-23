# Native power and screen unlock trial

On FreeBSD 16-CURRENT amd64, the 22 December 2026 trial used Clang 21.1.8
and local unsigned binaries in `bsd3-native-20261222`. The default boot
environment is unchanged. Source tree `173e8de3655c4291aa60490916f34cb19a494b0c`
was exported for validation. The desktop stack follows the
[native display trial](native-sessions.md), including the separate GDM
51.2 and GNOME Shell 51.2 patches under tests/native-trial.

## Why the unlock appeared frozen

After switching back to VT 10, seatd resumed DRM and input. Shell answered
a D-Bus ping but remained locked. GDM logged an unsupported activation
request during reauthentication. Its manager requires activation before
unlock, even when the session already owns the active VT.

The rebuilt GDM adapter asks bsddd to confirm the current foreground
session. Only the root owner of org.gnome.DisplayManager may request
unlock. The daemon rechecks membership, seat activity and the compositor
that reported the locked hint. It unicasts Unlock to that connection and
consumes the hint. Cross-VT activation remains unsupported. The private
test covers the signal, wrong sender, wrong target and replay.

## Power path

Build with `make native-power-trial`. The trial rc script starts
`bsd3-power-launch --reserve-ttyvb --hp-button --foreground` and tracks
bsddd-native-power. Both switches are hardware specific. The root child
accepts fixed one-byte operations over an inherited socket. The bus daemon
runs under _bsddd and verifies the original peer's native session,
foreground VT and operator credentials. PolicyKit checks the unique
sender with interaction disabled. The private policy and rule in
tests/native-trial/power go under share/polkit-1/actions and
share/polkit-1/rules.d respectively. The rule only checks group membership.
Only bsddd verifies login and activity, so other services must never use
these action IDs as proof of a local active login.

Inhibitors are pipes owned by a D-Bus connection and login. Block prevents
a request. Delay allows up to five seconds after the prepare signal before
cancellation. Idle blocks noninteractive sleep. Sleep also requires the
compositor's locked hint. The helper runs shutdown with fixed arguments.
The opt-in button kernel uses the existing HP S0 one-shot selector and zzz.
FreeBSD queues the transition asynchronously. The helper waits for devd
ACPI Resume before reporting wake. Failure disables further requests on
the channel. The selector is machine-global, so competing sleep requests
outside bsddd remain a risk. Do not assume firmware S3 is safe.

## Validation

Build mock-bsddd-power and test-native-display as a normal user, then run
`sudo /bin/sh tests/native-power.sh` from an operator account. The test
uses a private bus, synthetic devices, mock authority and recording socket.
It never executes a power operation. Native registry, trusted display with
GNOME Session 51, seatd and make check passed. Two host-specific credential
cases skipped. The previous GDM pidfile briefly prevented startup until
the old processes exited. Retrying brought up the greeter and desktop.
GNOME Session reported all three actions available while active and none
after switching away. The maintainer confirmed screen lock and unlock on
the laptop after the GDM fix. GNOME Shell and GNOME Session retained their
original PIDs, and ConsoleKit had no bus owner. This test used the running
desktop before the next-login updates. Shutdown, restart and
automatic suspend remain unverified. The desktop still has a ConsoleKit
call in its installed GNOME Settings Daemon suspend path.

## Next login changes, 22 December

The first suspend test used the original processes from the power trial.
Two replacements were staged atomically in the same BE from the
`5c74c9bcb5b7ad1b9a1cbd018850479eefb0ff19` follow-up.

* GNOME Session calls quit immediately after releasing its shutdown delay.
  The new adapter waits for the bounded power call to complete so that
  the daemon can still check the original sender. Building test-native-gsm
  before running tests/native-power.sh adds an actual GNOME Session 51
  adapter shutdown cycle to the recording fixture. That test passed, as did
  refusal of suspend with no lock confirmation and the default adapter test.
* For GNOME Settings Daemon 51.1 use the checked port archive and all
  port patches except patch-plugins_power_suspend. Apply
  tests/native-trial/power/gsd-lid.patch with -p1. This preserves the
  upstream login1 suspend call and takes lid notifications from UPower.
  The patch replay matched the built source. Only gsd-power was staged.
  The experiment requires BSD3_BUTTON_IDLE=1 in gsd-power's environment
  for automatic sleep and BSD3_BUTTON_LID=1 for lid sleep. Both remain
  unset for manual testing. The kernel lid
  action on this laptop remains NONE.

## Manual S0 trial and input recovery, 22 December

The native trial through `4392cba` reached the locked desktop after a
button wake. Neither keyboard nor trackpad responded. The manager emitted
both PrepareForSleep signals. The daemon retained DRM and reopened nine
input leases. On working VT round trips only DRM remained at enable time.
The seatd disable acknowledgement and reactivation were about 20 ms apart
on wake. The 250 ms VT poll could have missed the inactive interval. We
did not capture session activity signals or verify kernel input events.

The next build explicitly reports the locked session inactive before
dispatch. Mutter 51.2 uses that transition to suspend libinput. The daemon
waits for all non-DRM leases to be released within the existing five-second
preparation deadline. It rejects new device requests during the handoff.
On cancellation or helper completion, activity again follows the foreground
VT and seat readiness. The private test keeps the VT fixed and exercises
both refusal to release and successful reacquisition with DRM held.

After recovery on the daily seatd environment, a one-time boot of
`bsd3-native-20261222` ran the local FreeBSD 16 amd64 build from tree
`cf2a3b4e7d1747d9fcb3fbe40c2e62d61a74a555` with Clang 21.1.8.
The installed daemon matched the tested binary. ConsoleKit had no bus owner.

The maintainer confirmed one successful manual sleep and wake. The daemon
logged input release before dispatch. Only DRM remained at disable and
enable. When the helper returned, the seat was still inactive. After seatd
enabled it, the daemon resumed the retained DRM descriptor and logged nine
fresh input acquisitions on VT 10. The kernel reported a successful S0
button wake. This supports the missed activity transition hypothesis.

The maintainer confirmed repeated console round trips after wake. On two
returns to VT 10, the daemon resumed the retained DRM descriptor and
reacquired all nine input devices each time. Repeated sleep cycles and
automatic suspend remain unverified.
