# Session and device architecture

![Login, supervision and device control on FreeBSD](session-architecture.svg)

## Which components run together?

| Configuration | Session identity and activity | Device and VT owner | Power |
| --- | --- | --- | --- |
| Package default | ConsoleKit2 | ConsoleKit2 | ConsoleKit2 |
| Packaged seatd option | ConsoleKit2 plus the kernel VT check | libseat and seatd | ConsoleKit2 |
| Native laptop trial | Trusted GDM workers, process reapers and the registry in bsddd | libseat and seatd | Native helper and trial Polkit integration |

FreeBSD rc starts one login1 provider. The greeter and desktop each have a
Mutter controller. The bridge authenticates the original system-bus sender
and checks its session and controller ownership. An unavailable seatd
backend fails closed. Never run two device owners on the same seat.

### Login and logout

1. GDM opens the password conversation or the [optional fingerprint service](fingerprint.md).
   The latter requires a named local seat0 user. A keyring protected with
   the login password may still prompt after fingerprint authentication.
2. Each graphical login has a service supervisor, Dinit tree and session bus.
   FreeBSD pam_xdg manages the runtime directory. The greeter has a separate
   service graph.
3. [Turnstile](turnstile.md) can enroll selected PAM sessions. Its root-only
   socket tracks overlapping logins. It starts one additional Dinit manager per
   UID with a private control socket and an empty boot target. No graphical
   service or bus moves into that manager. Two logins by the same user share
   this manager while keeping separate session identities and controllers.
4. A controller disconnect releases its leases even if another login keeps
   the user manager alive. The last enrolled disconnect stops that manager.
   Turnstile records grant no seat, power or device privileges.

### Switching away and back

With [seatd](seatd-trial.md), the launcher reserves an unused VT, limits
its descriptor to VT_GETACTIVE and drops to _bsddd. On disable the bridge
pauses the controller, closes revoked input leases and retains the DRM
open file description. On enable it checks the active VT again, reopens
input and returns a duplicate of the retained DRM descriptor. Backend loss
or a failed reopen may end the controller. Test from a separate boot
environment with console recovery.

The [native laptop trial](native-sessions.md) also changes GDM enrollment,
greeter return, [Polkit](native-polkit.md) and [power](native-power.md).
Installing the optional packages leaves those changes outside the packaged
session path. See [hardware observations](STATUS.md) for the tested scope.

## Decision: C11 and a small native bridge

C matches PAM, libdrm, libinput, libseat, GLib and the relevant upstream ABI. Rust
could help a larger state machine, but it adds toolchain and FFI work before this
prototype has a confirmed need for it. Keep that decision open if the device and
session ownership model grows substantially.


What I actually use day to day is in [STATUS.md](STATUS.md). The numbered
list below is how the work was planned, including items that later landed.

## Milestones

1. **Read-only discovery (implemented, validation recorded separately):** typed
   ConsoleKit calls, selected sd-login functions, Manager/session D-Bus objects,
   isolated protocol tests, proper staged package layout.
2. **Seat/device lifecycle:** verify CanControlSession on FreeBSD, active-seat
   association, original caller UID/PID and controller identity. Implement
   TakeControl/TakeDevice/ReleaseDevice/ReleaseControl, descriptor transport,
   PauseDevice/PauseDeviceComplete/ResumeDevice and client-death cleanup. Test
   unauthorized callers, multiple controllers, logout, VT switch and daemon/backend
   restart. No success replies until actual ownership and revocation work.
3. **Native Mutter port:** enable the disabled native backend in an isolated ports
   build, resolve actual compile/runtime gaps in launcher, DRM, input, VT and
   udev compatibility. Preserve upstream licenses on any patches. Prove a native
   GNOME session on a VT, not a nested compositor inside Xorg.
4. **GNOME 49 startup:** audit the actual user-service graph and environment,
   dependency order, readiness, restart and shutdown semantics. Choose a narrow
   explicit supervisor integration/ports patch; evaluate existing BSD-capable
   supervisors before writing one. No general systemd unit parser or PID 1.
   GDM's userdb dependency is a separate boundary; first assess whether SDDM plus
   PAM is sufficient for login before taking on GDM.
5. **Desktop acceptance:** keyboard/mouse, accelerated display, lock/unlock,
   VT switch away/back, clean logout/login, device release on compositor death,
   multi-session rejection or correct support, and reboot recovery. Suspend and
   power actions remain separate tests with honest limits.

## Current protocol limits

The daemon owns login1 and exports a selected Manager, Seat and Session
interface. It is not a complete logind. Power and inhibit methods are
caller-authorized; a successful reply is not verified hardware suspend.
Device descriptor transport,
pause/resume and Active change signals exist; whether your GPU and input
stack honor them is between you and the hardware.
TakeControl/ReleaseControl authenticate the original peer and isolate backend
lifetimes; see [controller design](controller-lifecycle.md).
ListSessions resolves local usernames where available. Session IDs are ConsoleKit
object-path components, not Linux session numbers. Missing backend is an error;
no sessions is a valid empty result. Up to four Manager discovery requests run on workers. Each has a shared
three-second budget for backend calls. Excess requests receive LimitsExceeded.
Name service lookups can still take longer. Some subtree, property and
controller operations still call the backend synchronously. Session-list/property races return an error
rather than fabricating a consistent snapshot.

`sd_uid_get_sessions` implements the three active/online/closing filter modes.
`sd_uid_get_display` uses the oldest graphical `user` session, falling back to the
oldest open `user` session, and excludes greeters/closing sessions. Other new
systemd session classes, monitors, cgroups and user-unit queries are not supported.
Do not mistake this subset for full sd-login ABI/semantic compatibility.

## Privilege boundary to preserve

D-Bus authenticates the client's bus connection. A proxy calling ConsoleKit under
its own identity cannot claim that ConsoleKit authenticated the original caller.
PowerOff, Reboot, Suspend, Hibernate, HybridSleep, the matching Can* methods
and Inhibit therefore ask PolicyKit CheckAuthorization about the original
unique name (subject kind system-bus-name, no user interaction). ConsoleKit
Can* on this daemon's connection answers for the service account and cannot
authorize the caller. There is no FreeBSD base call that presents another uid on an
existing system-bus socket. The caller must also be a non-root member of
`bsddd_power_group` (default `operator`, set in rc.conf) and own an active
local ConsoleKit session. uid 0 never passes, including when PolicyKit would
allow root. A missing authority, a challenge, or any lookup error is a denial.
The shipped PolicyKit rule returns yes only for a local active member of
the operator group, and no for root and every other subject, because those
action ids are shared with any PolicyKit client. Keep the rule aligned with
that knob; if the two disagree, the call stays denied.
The daemon serializes power authorization on a worker and limits outstanding
requests to 32. After authorization, a power action runs asynchronously with
a 30-second reply timeout. ConsoleKit supplies the sleep and shutdown signals
that BSD³ relays, so these signals also cover transitions started elsewhere.

Before control methods exist, specify caller credentials, ownership, per-client
backend connections or a native device broker, revocation and disconnect handling.
Never accept a client-supplied UID as authorization. Do not gain device access by
making all input devices world-readable or running the desktop as root.

## Development environment

I build and test on disposable FreeBSD VMs. The laptop is where I find out
whether a session is actually pleasant. A headless VM passing tests is not
the same thing.
