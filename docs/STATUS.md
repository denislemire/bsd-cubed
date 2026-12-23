# What I have running

Updated 23 December 2026. Dated notes in this directory are older lab
scribbles. This page and the root README are the current story.

## Turnstile laptop trial, 23 December

The laptop now runs and boots `bsd3-turnstile-20261223` by default, cloned from
`bsd3-native-20261222` with bsddd-native-power and seatd 0.9.3_2.
The previous `bsd3-seatd-05d21d5` with ConsoleKit remains available for recovery.
The clone adds an optional GDM password-session hook and Turnstile 0.1.11.
Console and SSH PAM policies are unchanged. After reboot the patched
GDM worker and gsd-power matched the tested binaries. Turnstile recorded
the new GDM login on VT 10 and the lid flag was still set.

The [offline test](https://github.com/denislemire/bsd-cubed/blob/93dacd06b024826b052cdd2f41ac534ba4afff28/docs/turnstile.md) passed twice with the private SSH-signed
FreeBSD 16 amd64 package from the [port recipe](https://github.com/denislemire/bsd-cubed/pull/58).
Package SHA256 is `090e9dc552e9b3ffd9f03025bec45c584624e96f7c0e76f1d00432465ac85f6c`.
The maintainer confirmed login, lock, unlock and virtual console switching.
Turnstile recorded one GDM Wayland login on seat0, VT 10. On return to
VT 10 the bridge resumed the retained DRM lease and acquired ten devices.
Native login1 mapped GNOME Shell to the active user session and found no
session for Turnstile's separate Dinit 0.19.4 process. Its internal boot
target was started. The graphical Dinit still runs GNOME and its settings
services.

On the first logout Turnstile removed the user and session records and
both user Dinit processes exited. The desktop went black. Seatd removed
the VT 10 client and GDM reported an activation denial. The native
ConfirmActive method requires a display that is already active. The
existing greeter resumed on VT 9 after manual switching. A fresh login
registered on VT 10 and the next logout returned to a newly started
greeter on VT 9. Turnstile again showed no enrolled users.

The live greeter used VT_PROCESS. The old GDM worker required VT_AUTO
when reopening the initial VT and silently skipped an open failure.
The [worker trial](native-sessions.md#return-to-the-greeter-23-december)
now accepts a registered greeter in VT_PROCESS. The maintainer confirmed
two successful logout and login cycles after the fix. Both a fresh greeter
and a retained greeter returned automatically on VT 9. Turnstile showed
one current login on VT 10. GDM still warned about restoring terminal
attributes on exit.

Separately, the Wi-Fi DNS server and local Unbound timed out on public
queries. The laptop now uses local Unbound with Cloudflare for public
lookups and Wi-Fi DNS for its advertised domains. A system lookup still
timed out with search suffix expansion. After disabling that expansion,
repeated system lookups passed. Use fully qualified local names. Local
DNS still depends on the network server.

Manual suspend and resume worked. The bridge released input before sleep,
resumed the DRM lease on VT 10 and reported ACPI Resume after 15 seconds.
The same GNOME Shell and shared Dinit survived. CanSuspend still returned
yes. Closing the lid did not trigger another suspend. UPower detected a
lid, but the running gsd-power lacked `BSD3_BUTTON_LID=1`. The previous
[lid trial](native-power.md) enabled it for one session only. The kernel
lid action remains NONE.

The local Dinit service at
`/usr/local/share/bsd-cubed/gnome49/services/gsd-power` now launches
gsd-power through `/usr/bin/env BSD3_BUTTON_LID=1`. The original is
saved beside it with suffix `.before-turnstile-lid`. A package upgrade
may replace this local change. Dinitcheck passed. After restarting only
the power service, the running process had the lid flag and no idle flag.
The GNOME session dependency was restored and the power service owned
its bus name. The lid flag survived a fresh login.

UPower recorded a lid close two seconds after VT 10 became active.
No sleep request followed during the 34 seconds the lid stayed closed.
The [updated power service](native-power.md#lid-close-during-vt-return-23-december)
rechecks a pending close when GNOME's eight-second safety timer expires.
On the next test the lid closed 20 seconds after activation. The laptop
suspended one second later and resumed after 121 seconds. The bridge
resumed the retained DRM lease and reacquired ten input devices. This
verified normal lid suspend. A close within eight seconds of activation
still needs a hardware retest.

## Native registry boot trial, 22 December

A [one-boot experiment](native-sessions.md#trusted-display-trial-22-december-2026)
in `bsd3-native-20261222` uses GDM/PAM enrollment, native session tracking
in bsddd and seatd. ConsoleKit activation is disabled in that clone.
The first greeter went dark when the registry dropped its live worker.
After installing the kqueue fix and restarting bsddd and GDM, the
maintainer reached GNOME on VT 10. The greeter remained registered on
VT 9. A subsequent one-time boot reached the desktop with the fix.
GDM initially failed to unlock after reauthentication. The retry uses
a targeted Unlock signal after GDM authentication. With the power trial
running, GNOME reported Power Off, Restart and Suspend available on VT 10
and unavailable from the inactive desktop on VT 2. The maintainer confirmed
a successful screen lock and unlock on the laptop. The same GNOME Shell
remained registered on VT 10. The first manual S0 wake returned to the
lock screen with an unresponsive keyboard and trackpad. On the next
native boot the maintainer confirmed a successful manual sleep and wake.
The daemon waited for input release before suspend and logged nine fresh
input acquisitions after wake. See [the trial notes](native-power.md).
The maintainer also confirmed repeated console round trips after wake.
The updated GNOME Session and Settings Daemon power binaries are running.
On the first lid test, UPower saw the lid close and reopen, but the
power helper had exited and the laptop stayed awake. After restarting
bsddd and GDM with `b71fc9a`, closing the lid suspended the laptop.
The kernel confirmed button wake after about 104 seconds. The helper
timed out waiting for devd but survived. All three power controls
remained available and nine input devices were reacquired. Lid suspend
is enabled for this session only. Idle suspend remains off. The revised
wake timeouts are staged for the next daemon start.

Airwave and the local WireGuard tile both depend on Airwave status.
In the native trial, a read-only Polkit rule now checks the original
subject against the active user session in bsddd. The desktop received a
connected snapshot and an unrelated account was denied. Joining Wi-Fi
networks remains unavailable through Airwave in this trial. No tunnel
changes were tested.

## Packaged seatd candidate, 22 December

The clean one-time boot of `bsd3-seatd-05d21d5` reached GNOME Shell on
FreeBSD 16 amd64 without a service restart or manual permission changes.
The greeter acquired ten devices on VT 9. The user session acquired ten
on VT 10 and ConsoleKit reported it active. The greeter then disconnected.
`bsddd-seatd` owns login1 as `_bsddd`. Package checks and `dinitcheck`
passed. Both seatd executables, the rc script and all eleven service
definitions match the private signed 05d21d5 archive. The definitions
have mode 0644. After the hardware checks, `bsd3-seatd-05d21d5` became
the persistent default for daily use. Both `bectl list` and ZFS `bootfs`
confirmed the change. The previous environment `bsd3-seatd-56-20261222`
remains available for rollback. The package is still a private trial.

The maintainer confirmed console switching and reported no keyboard input
after an unlock. During the console check GNOME Shell answered D-Bus and
reported the screen unlocked. Two subsequent VT returns restored all nine
evdev descriptors in the same Shell process. The maintainer then confirmed
successful lock and unlock, followed by logout and login. No service
restart was needed. The initial loss of keyboard input remains unexplained.

The maintainer also confirmed one successful suspend and resume after
logging back in. The same GNOME Shell process survived. On wake bsddd
resumed the retained DRM descriptor on VT 10 and reacquired all nine
input devices. Shell reported the screen locked and then unlocked.
Long sleeps and repeated cycles remain untested on this build.

### Earlier packaging failure

The running environment during initial staging was `bsd3-native-20261222`.
The separate `bsd3-seatd-rc11-20261222` clone of the previous default
selects seatd with a dedicated socket and reserved ttyvb. Only the locked
`bsd-cubed` package changes from 0.2.0.a3_10 to 0.2.0.a3_11. This is a
private signed FreeBSD 16 amd64 trial. Four signed release builds remain
pending. The daily trial section below covers the earlier experiment.

The one-time boot of d511eff reached GDM. On first login, Dinit reported
permission denied loading `gnome-session`. All eleven service definitions
were root-owned mode 0600 in the signed archive. The greeter had acquired
devices on VT 9, but the user session failed before requesting them.
Restoring the definitions to 0644 on the trial BE let the ordinary user
run `dinitcheck` successfully. The build now sets the mode explicitly and
checks the packaged service entries. The new check rejected the original
archive and passed on a rebuild under umask 077, with all eleven entries
at 0644. That first trial used manually corrected modes.

Returning to the greeter after the failed login left a black screen despite
a retained DRM resume and reopened input on VT 9. Restarting GDM allowed
the next login to start GNOME Shell on VT 10 with all ten devices. The
maintainer confirmed login and repeated console-to-desktop round trips.
The system log recorded retained DRM resume on VT 10 and the original user
Shell process stayed alive. Greeter redraw after a failed login remains
open. The clean boot above exercised a successful login.

During staging, a private runtime directory initially hid the linker
hints and a root-only D-Bus directory prevented service access. Restoring
the hints and allowing directory traversal fixed the fixture. Both rc
paths acquired login1. The seatd variant refused a missing socket and
reacquired the name after a forced exit and manual start with no clients.
The first package emitted a service jail warning because the status and
stop probes preceded rc initialization. The revised script applies the
same per-service or global default before those probes.

## Earlier daily seatd trial, 22 December

The laptop previously booted `bsd3-seatd-56-20261222` by default on FreeBSD 16
amd64. The previous environment `HPBSD-gnome-s0-resume-20261220` is
available for recovery from the loader menu.

The trial first ran the private signed build of db79c56 with seatd 0.9.3_2. GDM drew
the greeter on VT 9. First login failed when the inherited console
descriptor no longer returned the active VT. After restarting GDM and
the bridge the maintainer reached GNOME on VT 10. Switching to VT 2
worked. On return, the terminal bell was audible but the panel still
showed the text console.

The clone now runs a local unsigned test build from Git tree
`561aa9af82221ae2bfa56c9d49a67557f4dec0e9`. It retains the DRM lease
and uses ttyvb for the restricted VT query. After a service restart,
the user session acquired ten devices on VT 10. The maintainer reported
that redraw worked again. Four returns from VT 2 showed the original
DRM lease resuming on VT 10 with the same GNOME Shell process.

After a reboot into the same clone, GDM and the user session started
without a service restart. The bridge resumed the original DRM lease
on two returns from VT 11. The [trial notes](seatd-trial.md) cover the
evidence and remaining tests.

## GNOME 51 with GDM

FreeBSD 16.0-CURRENT amd64 is running GDM 51.2, GNOME Shell 51.2,
Mutter 51.2 and GNOME Session 51.0_1 with the 0.2.0.a3_10 daemon package,
ConsoleKit 2.0.0_6 and Dinit 0.19.4. The maintainer logged in after the upgrade.
Console switching and locking still need confirmation on 51.2.
Airwave 0.1.0.a4_2 is installed. The [catalog](PACKAGES.md) separates
the signed preview, collection builds and optional ports.

### Image formats, 20 December

The FreeBSD 16 amd64 laptop runs glycin-2.2.6_1 and loupe-51.2_1.
The previous viewer rejected HEIF even though thumbnails worked.
Loupe displayed HEIC, HEIF, AVIF, SVG, SVGZ, JPEG XL and PNG test files
on an isolated X display. The Files previewer rendered AVIF there too.
The shared library rendered SVG at multiple sizes. The loader tests used
still images. Other architectures still need graphical testing.

### Power menu recovery, 20 December

After wake, GNOME reported the session inactive while ConsoleKit
reported the same session active. A private bus reproduced the mismatch
when the final activity notification was missing. The patched session
service rechecks activity after resume and on power requests. Tests
covered timeout recovery and permanent session removal. The FreeBSD 16
amd64 laptop booted the local trial and reported Restart, Suspend and
Power Off available. A hardware wake test with this revision is pending.

### Suspend and AirWave trial, 20 December

A FreeBSD 16 amd64 test environment returned from an attended S0 idle
cycle via the power button after 110 seconds between log entries.
The operator confirmed that the display, keyboard and trackpad recovered.
The GNOME trial used a separate machine-specific ConsoleKit helper and
a seven-minute battery idle timeout. Neither is a package default.
Platform residency and battery savings remain unmeasured.

Polkit rejected the unprivileged AirWave daemon’s check on another
identity. Declaring the daemon as owner of its read and connect actions
restored status reads for the active session. An unrelated account was
denied. No network change was attempted.

### Keyring login trial, 20 December

A FreeBSD 16 amd64 boot environment with a corrected GNOME Keyring 51.1
daemon and PAM module completed a GDM login. The Secret Service reported
an unlocked login collection and a live control socket. The test account
also needed a separate collection migration. The port leaves existing
keyring files alone.

### Local GDM greeter trial, 20 December

The laptop now runs an unsigned local build of GDM 51.2 at the same
package version. It checks FreeBSD DRM primary nodes before waiting for
udev and keeps the graphics retry pending across text VT switches.
After a clean logout and service restart the greeter registered on VT9
within five seconds. ConsoleKit then reported an active user session on
VT10. Repeated logout and login, late driver startup and cold boot
remain unverified. The local greeter theme override was preserved.

### GNOME 51.2 upgrade trial, 17 December

The laptop booted into `HPBSD-gnome51.2-ci-20261217` and it is now the
default. The prior `HPBSD-gnome51-ci-20261217` remains available for recovery.
The clone received 27 upgrades from the [signed snapshot](https://pkg.bsd3.sh/FreeBSD:16:amd64/gnome51/snapshots/71c76221783cb7066c6ec426838166f380e85083-447/provenance.txt).
The [build notes](GNOME51-UPDATE.md) record CI and toolchain details.
Package locks and the custom GNOME Console build are preserved.

The GDM upgrade replaced the local greeter launcher and lost its
`G_RESOURCE_OVERLAYS` setting. Restored that line from the previous
environment. Dinit validated the service graph and the GDM account
loaded the custom background and all three stylesheets. Visual confirmation
of the restored greeter is pending.

### Nautilus wallpaper, 13 December

The signed [portal add-on](https://bsd3.sh/changelog/#wallpaper)
`xdg-desktop-portal-1.22.1_3` replaced `1.22.1_2` on FreeBSD 16 amd64.
The maintainer confirmed that **Set as Background** in Files changes
the wallpaper in the live GNOME 51 session. Separate tests verified
PNG and AVIF previews under headless Mutter. FreeBSD 15 remains untested.

### GMarkdown, 13 December

The signed local FreeBSD 16 amd64 package `gmarkdown-0.1.0_2` replaced
`0.1.0_1`. Its source is [GMarkdown 99ed3b4](https://github.com/denislemire/gmarkdown/commit/99ed3b43a2acefbd913f92ef95a4d9b41f597aa7).
The installed file checks passed. In a private Xvfb session the installed
app matched the [dark welcome page](https://bsd3.sh/assets/gmarkdown.png).
The source build also rendered the light theme and a README. The isolated
test used GTK's simple input method after IBus recursed during startup.
Existing desktop windows were left open. Public packages remain pending.

### Local bridge upgrade, 13 December

The installed package is now **bsd-cubed 0.2.0.a3_10** for FreeBSD 16
amd64. The running daemon is still **0.2.0.a3_8** as of the post-install
check. A normal reboot will start the new binary. Avoid restarting the
service while GNOME holds device leases.

The local release came from signed commit `5ca9886` with USERSESSION
enabled, using Clang 21.1.8 and FreeBSD ports revision
`fb0c87a9427309fc7b554507df9a57426379bee5`. The package and checksum manifest were
SSH-signed and verified before installation. This was a local upgrade,
separate from the public FreeBSD 15 preview. The previous _8 package
and the existing ConsoleKit package were built for FreeBSD 15.
Only bsd-cubed changed. Its lock was restored and the checksum and
dependency checks passed.

The active boot environment remained `HPBSD-wifi36-txq-20261211`.
The inactive rollback clone is `bsd3-before-5ca9886`. A copy of the
previous package is under `/var/backups/bsd3-before-5ca9886/`.

The [four bsd3ctl commands](../README.md#inspect-a-running-desktop) ran
as an ordinary user before and after installation. The same process owned
login1 throughout. The client reported one session and one seat. The
private-bus tests also covered invalid arguments, a missing service, zero
sessions and malformed session data. An initial assertion named a mock
session outside the returned list. Correcting it to check a listed ID and
the exact count allowed the suite to pass.

After reboot, repeat `bsd3ctl status` and `bsd3ctl doctor`, then check
GDM login, VT switching, lock, unlock and logout. These physical checks
are still pending for _10. See the [earlier review](review-2026-12-13.md)
for the daemon changes carried forward from the uninstalled _9 build.

## Earlier FreeBSD 15.2-STABLE checks

FreeBSD 15.2-STABLE booted the GDM environment as its persistent default.
The physical laptop passed GDM password login, GNOME Wayland startup,
logout back to the greeter, console switching and password unlock after
idle. During the lock check, the Shell screensaver became active and the
ConsoleKit session reported `LockedHint=true`. The test restored the
15-minute idle timeout. See the [GNOME 51 patch guide](gnome51-patches.md).

On 4 December 2026, the laptop's `HPBSD-stable15-security-20261202` boot
environment received a local build of GNOME System Monitor 51.1_1.
An isolated X11 session on the laptop verified that the installed
File Systems view displays `zroot/usr/src` as the device and `/usr/src`
as the mount point. It also verified the EFI device label.

## Earlier GNOME 51 package trials

The laptop was running FreeBSD 15.2-STABLE in the GNOME 51 trial boot environment. Files 51.1, Papers 51.1 and Sushi 51.2 are installed. Evolution and Evolution Data Server 3.62.1 are installed alongside GNOME Shell 51.1_1, Calendar 51.0_1 and Folks 0.15.12_1, rebuilt for the new shared libraries. Installed-file checks passed, and Files and Papers reported version 51.1. Interactive file previews, mail and the logout/login cycle still need desktop validation with this batch. Epiphany 51.1 and WebKitGTK 2.54.3 are now installed. With the FreeBSD IPC fix supplied to an isolated browser process, GTK 4.24.1_1 reported 495 DMA-BUF format/modifier combinations and WebKit painted the expected pixels on Intel ADL-N. WebKitGTK 2.54.3_1 is installed. Accelerated painting and WebGL readback passed without the IPC workaround. The GNOME 51 environment is selected for both the current and next boot. [Laptop deployment and verification](https://github.com/denislemire/hpbsd-lab/blob/d0c618f/docs/gnome51-laptop-2026-11-24.md).

The running BE has `bsd3-gnome51-desktop-51.1_2` installed from the
laptop candidate repository. Its 40 direct dependencies include Loupe,
Contacts, GNOME Keyring and the corrected IBus GTK 4 input method.
See the [architecture review and package priorities](gnome51-desktop-review.md).
The internal main-branch channel still awaits publication.

Contacts 51.0 and Keyring 51.1 are installed from the laptop candidate
repository. Contacts passed all 13 upstream core and vCard tests. A disposable
local Evolution address book passed create/read/delete. A fresh 51.1 Secret
Service process unlocked and retrieved a test item written by 48.0, using a
private bus and disposable home. This check exercised stored data compatibility;
PAM unlock on the next real login remains a separate check.

Loupe 51.0 rendered a PNG and a JPEG on the laptop. Both tests sampled the
displayed red and blue regions under Xwayland. The stock IBus 1.5.34_1
GTK 4 module recursively constructed a text view during input-context setup.
The first test exhausted memory and the kernel killed Loupe and a Firefox
process. IBus 1.5.34_2 gets styling from the existing client widget. With the
new module, the pixel checks passed under a virtual memory limit. A native
Wayland GTK 4 text view also constructed and accepted text with IBus selected.
The stock GTK 3 module source was left intact.

## GNOME 49 baseline

GNOME Shell 49.10 on Wayland, FreeBSD 15-STABLE. SDDM on labwc gets me in;
ordinary apps and logout work. Package set:
[v0.2.0-alpha3](https://github.com/denislemire/bsd-cubed/releases/tag/v0.2.0-alpha3).
Overlays under `packaging/freebsd/`. `make test` is a private-bus protocol
check, not a desktop.

## Remaining checks

- Console does not redraw after some VT switches ([issue 27](https://github.com/denislemire/bsd-cubed/issues/27))
- Ctrl+Alt+Fn VT shortcuts
- Sleep/unlock and camera
- Pretending this is full logind (it is not; no fake `libsystemd.pc`)

Your hardware will invent new problems. That is fine.

GNOME 47 was the first thing that booted. GNOME 49 was the previous desktop. Some
libraries keep their own numbers (gnome-desktop 44.5 is a GNOME 49 pick, not
a leftover 47 port).
