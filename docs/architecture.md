# Architecture

## Decision: C11 and a small native bridge

C matches PAM, libdrm, libinput, libseat, GLib and the relevant upstream ABI. Rust
could help a larger state machine, but it adds toolchain and FFI work before this
prototype has a confirmed need for it. Keep that decision open if the device and
session ownership model grows substantially.

The current components fit together as follows.

```
GNOME/Mutter clients
    | typed login1 D-Bus + selected sd-login ABI
    v
BSD³ compatibility layer
    | session discovery          | device ownership       | session startup
    v                            v                        v
ConsoleKit/PAM              ConsoleKit device leases   Dinit user graph
    |                            |                        |
FreeBSD sessions            DRM/input/devfs/VT         ordinary processes
```

Session discovery, controller lifetime, Seat objects, descriptor
transport/pause-resume and the shared GNOME 49/51 user-service graph exist. KVM can revoke
input and switch VTs; my laptop drew real frames. ConsoleKit2 is the session
source of truth. Do not run ConsoleKit, seatd and BSD³ as competing DRM/VT
owners.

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
