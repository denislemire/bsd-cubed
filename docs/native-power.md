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
ACPI Resume before reporting wake. A failed sleep returns an error.
Loss of the private channel disables further power requests. The selector
is machine-global, so competing sleep requests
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
automatic suspend were still unverified at that point. The original
GNOME Settings Daemon suspend path still called ConsoleKit.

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
  for automatic sleep and BSD3_BUTTON_LID=1 for lid sleep. Both were
  unset during the manual S0 test. The kernel lid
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

## Lid test and loss of power controls, 22 December

For the attended lid test, only the running user session’s gsd-power
was restarted with `BSD3_BUTTON_LID=1`. The session dependency was restored
and the Dinit environment override removed after launch. Idle suspend
remains disabled. A fresh login returns to manual suspend only.

UPower reported both lid closure and reopening. No suspend was dispatched.
The helper was a zombie and the daemon had closed its inherited power
channel. CanSuspend, CanReboot and CanPowerOff all returned `na`. The
earlier manual wake restored input, but that also happens when the helper
fails. At wake devd dropped an unresponsive client. The logs do not
identify that client or establish why the helper exited. Check all three
capabilities before and after the next wake. Replacing the private channel
requires a fresh daemon and display session.

## Power helper recovery trial, 22 December

The earlier helper exited on a failed sleep reply. The daemon treated
that reply as a lost connection. A private bus replay with a zero reply
reproduced the disconnect on the old daemon. The revised helper reports
failure for that request and waits for another authorized operation. It
checks the S0 selector anew on every attempt. There is no automatic retry.
The daemon restores session activity on failure and keeps the channel.
Unsolicited or malformed replies, channel loss and a missing reply past the
deadline still disable power operations.

The helper requests a 256 KiB devd receive buffer for resume bursts and
logs the outcome of the ACPI wait. A larger buffer is a precaution. The
original devd disconnect remains unattributed. The daemon automatically
reaps an exited helper. Only the launcher child waits for actuator exits.

Run `make test-power-channel` to test the production packet loop with a
recording callback. The private power fixture now checks input recovery,
all three capabilities after a rejected sleep and two successful simulated
cycles, and refusal after an unsolicited packet. Neither test invokes zzz
or shutdown. Hardware validation requires a fresh daemon and login.

The clean FreeBSD 16 amd64 build (Clang 21.1.8) from tree
`4cf7268785a639c6dad88574c35a62f9c8e3dccb` passed both tests, the
native registry, trusted display with GNOME Session 51, seatd and
`make check`. Two host-specific credential cases skipped. Both trial
binaries were staged in `bsd3-native-20261222` and compared byte for
byte with the build. The installed launcher's VT probe returned VT 10.

After restarting bsddd and GDM with `b71fc9a`, the new login had a live
root helper and all three power capability queries returned yes. The
session-only lid setting was reapplied to gsd-power.

UPower reported lid close and reopen. Input release preceded suspend.
The kernel reported successful button wake about 104 seconds after seat
disable. The helper logged a devd timeout at wake, before the ACPI resume
script logged its return. The same helper, daemon and GNOME Shell survived.
All nine input leases were acquired anew and CanSuspend, CanReboot and
CanPowerOff still returned yes. No shutdown or restart was exercised.

## Long sleep follow-up

Both the helper’s 60-second devd wait and the daemon’s 90-second reply
wait could expire while userspace was frozen. After dispatch, each now
samples monotonic time at least once a second while runnable and discounts
the part of the longest gap beyond one second. This accommodates one
sleep of arbitrary length. A scheduling stall can also extend the wait.
Repeated stalls cannot continually reset it. A time gap never proves
wake. The helper still requires the ACPI Resume notification and a ready
selector. The five-second preparation deadline is unchanged.

The packet test simulates the observed gap, eight hours, three days and
thirty days, including timeout if no reply arrives after userspace resumes.
Hardware validation of the timing change is pending.

The clean build of tree `e341f6952ab199b31f312ff6c51ae5e467001d2a`
passed the packet tests, the private power fixture and `make check`.
Both binaries were installed in the trial and compared with the build.
The running daemon and helper are still from `b71fc9a`.

## Airwave status after wake

Wi-Fi reassociated and DHCP restored the link within two seconds of
wake. Both Airwave and the local WireGuard extension read Airwave's
Snapshot. The service returned NotAuthorized in the native session.
Airwave submits the original system bus sender to Polkit. The installed
policy expects an active session, which stock Polkit did not recognize.

For this trial, build `bsd3-native-active` and install it under
`/usr/local/libexec` before enabling
`tests/native-trial/power/48-bsd3-airwave.rules` in the Polkit rules
directory. The unprivileged helper checks Polkit's subject PID and
account against one native registry snapshot. It requires membership
in the active non-greeter session. This PID-based check is limited to
the Airwave read action. It does not pin a process descriptor and must
not be used to authorize device control or network changes.

The desktop received a completed connection snapshot. An unrelated user
was refused. The connect action remained denied. Both extensions were
enabled. Tile rendering and tunnel operations were not verified.

## Lid close during VT return, 23 December

On bsd3-turnstile-20261223 the session became active two seconds before
UPower reported lid closure. It remained active through reopening 34
seconds later. No PrepareForSleep signal or suspend dispatch followed.
GNOME Settings Daemon 51.1 restarts its eight-second display safety timer
on session activity changes. The first FreeBSD patch discarded the close
during this interval.

The revised tests/native-trial/power/gsd-lid.patch remembers one pending
close. Reopening or losing activity cancels it. When the timer expires,
recheck UPower, activity, external displays and session inhibitors without
replaying the sound. Missing inhibitor state blocks suspend.

On FreeBSD 16 amd64 the original rebuilt binary matched the installed
one after stripping debug data. Patch replay matched the modified source.
A temporary C harness exercised the actual policy and timer functions
with simulated inputs, including repeated expiration, reopening, external
display, inactivity, missing inhibitor state, inhibition and disabled lid
policy. The SSH-signed trial gsd-power has SHA256
950979903d41c003cd25b6f3bf682cb5efb1b271c28d10554557a2ba7ef7db8b.
Only the power service was restarted. Its bus name and Dinit dependency
were restored.

On the next laptop test the lid closed 20 seconds after activation.
PrepareForSleep was emitted in the same second. Input release preceded
ACPI suspend. After 121 seconds the helper saw ACPI resume and the
bridge resumed the retained DRM lease on VT 10 and reacquired ten input
devices. GNOME Shell, both Dinit instances and the helper kept their PIDs.
The close fell outside the eight-second window, so the deferred path
still needs a hardware test.
