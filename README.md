# BSD³ — BSD Desktop Daemon

A little daemon with no ambition to become PID 1.

I wanted GNOME on FreeBSD without dragging systemd along, so I built a small
C11 bridge (`bsddd`) from the login1 / `sd-login` bits GNOME actually calls
to ConsoleKit, PAM, devfs and rc. It is a subset, not a logind clone. There
is no systemd in this tree.

BSD³ also maintains [GNOME 51 packages](docs/PACKAGES.md) for FreeBSD
15 and 16 on amd64 and aarch64. The [installation handbook](https://bsd3.sh/handbook/)
covers the signed FreeBSD 15.2-RELEASE and 16-CURRENT previews.
See the [maintenance build notes](docs/GNOME51-UPDATE.md) for targeted
CircleCI updates and the GNOME 51.2 release. Check the
[release manifest](https://bsd3.sh/releases/) before choosing a snapshot.
See the [December desktop refresh](docs/desktop-refresh-2026-12-26.md) for the build and upgrade checks.
The FreeBSD 16-CURRENT laptop now runs Shell, Mutter and GDM 51.2.
Login worked. See [desktop status](docs/STATUS.md) for remaining checks.

[![GNOME 51.1 Settings and Quick Settings on FreeBSD 16-CURRENT](https://bsd3.sh/assets/desktop.png)](https://bsd3.sh/)

Captured in an isolated session with sample Wi-Fi names. See the
[GDM greeter](https://bsd3.sh/assets/gdm.png) in test mode and setup for the
optional [Airwave](https://bsd3.sh/handbook/#airwave),
[Bluewave](https://bsd3.sh/handbook/#bluewave),
[WireGuard](https://bsd3.sh/handbook/#wireguard) and
[GMarkdown](https://bsd3.sh/handbook/#gmarkdown) ports.
The [OmniBook package](packaging/freebsd/omnibook-hotkeys) is hardware
specific and excluded from every desktop metapackage.

The earlier GNOME 49 and SDDM release is available as
[v0.2.0-alpha3](https://github.com/denislemire/bsd-cubed/releases/tag/v0.2.0-alpha3).

The [GNOME 51 patch guide](docs/gnome51-patches.md) maps the desktop and
login paths to their FreeBSD port recipes and tests.

If it works on your machine and you like it, I am glad. If it breaks, you
get to keep both pieces. BSD-2-Clause; see [LICENSE](LICENSE) and
[THIRD_PARTY.md](THIRD_PARTY.md) for GNOME/GPL consumers.

Suspend/resume with a locked session, camera support, and remote GDM login
still need separate qualification.

A slightly more itemized list is in [docs/STATUS.md](docs/STATUS.md). How the
pieces fit is in [docs/architecture.md](docs/architecture.md). Dated files
under `docs/` are lab notes from along the way. The [native session
experiment](docs/native-sessions.md) has a private bus fixture and a
separate FreeBSD 16 amd64 laptop trial.

## How BSD³ fits into GNOME

See the [combined session architecture](docs/architecture.md) for login, Turnstile, device ownership and logout. The diagram below shows the package configurations. The laptop also tests
[native GDM enrollment](docs/native-sessions.md) and a
[power helper](docs/native-power.md) in place of ConsoleKit. The separate
[Turnstile port](docs/turnstile.md)
starts a per-user Dinit instance for enrolled logins. The graphical Dinit
continues to supervise GNOME for each login.

GDM starts a login session. Mutter needs graphics and input devices for
the greeter and again for the logged-in desktop. Both use the same login1
interface. FreeBSD rc starts one implementation of that interface at boot.

```mermaid
flowchart TD
    GDM["GDM + PAM"] -->|register session| CK["ConsoleKit2"]
    GDM -->|start user session| Init["BSD³ session launcher + Dinit"]
    Init --> Shell["GNOME Shell + Mutter"]
    Shell -->|login1 over system D-Bus| B["bsddd as _bsddd"]
    B -->|check caller PID, session and activity| CK
    B -->|authorize power requests| P["Polkit"]
    B -->|approved power operations| CK
    B -->|one controller per session| Choice{"rc device backend"}
    Choice -->|consolekit · default| CD["ConsoleKit device control"]
    Choice -->|seatd · opt-in| L["libseat inside bsddd-seatd"]
    L -->|private group socket| S["seatd"]
    L -.->|check active VT via restricted fd| VT["FreeBSD vt"]
    CD --> HW["FreeBSD DRM, evdev and VT switching"]
    S --> HW
```

The choice applies to device control only. ConsoleKit still tracks sessions
and handles power in both configurations. An unavailable seatd backend
fails closed. Switching backends requires stopping the old service first.

### What happens during a VT switch with seatd

```mermaid
sequenceDiagram
    participant M as Mutter
    participant B as bsddd-seatd
    participant C as ConsoleKit
    participant S as seatd via libseat
    M->>B: TakeControl and TakeDevice
    B->>C: Verify original caller and active local session
    B->>B: Check kernel VT and device allowlist
    B->>S: Open device for this controller
    S-->>B: Device descriptor
    B->>B: Recheck identity, session and VT
    B-->>M: Pass descriptor over D-Bus
    S->>B: Disable seat on switch away
    B->>B: Close input leases and keep DRM reference
    B-->>M: PauseDevice (force)
    B->>S: Acknowledge disable
    S->>B: Enable seat on return
    B->>B: Revalidate controller and devices
    B-->>M: ResumeDevice with reopened input and duplicated DRM
    M-->>B: ReleaseControl or bus disconnect
    B->>S: Release leases and close controller connection
```

Keeping the DRM file description lets Mutter recover the same graphics
state on return. See [seatd setup and trial results](docs/seatd-trial.md)
for the reserved VT requirement, failure cases and rollback steps.

## Inspect a running desktop

With `bsd-cubed-0.2.0.a3_10` or newer, run these as your ordinary user.
The first two commands are useful when reporting a problem.

```sh
bsd3ctl status
bsd3ctl doctor
bsd3ctl sessions
bsd3ctl seats
```

`status` reports the login1 owner, PID and counts. `doctor` checks the
system bus, ConsoleKit and login1, then tests both lists. A desktop with
no sessions can pass. These checks do not exercise login, locking or
device handoff. The tab-separated lists include user and session details.
Review them before sharing. See [bsd3ctl(1)](man/bsd3ctl.1) for output,
environment and exit status.

## Build

On FreeBSD, install deps as root, then build as yourself:

```sh
/usr/local/sbin/pkg install pkgconf glib dbus consolekit2 dinit python312
make
make check PYTHON=python3.12
./bsddd --probe
make DESTDIR=/tmp/bsd3-stage PREFIX=/usr/local install
```

`make check` includes Dinit session checks and uses a private D-Bus and a fake ConsoleKit. It never talks to the
system bus. `--probe` only reads whatever ConsoleKit is already doing; no
sessions is a valid answer. The install honors `DESTDIR`/`PREFIX` and stages
the native binaries. The port supplies the disabled rc.d service and bus policy.

The public header is `<bsd3/sd-login.h>`, not `<systemd/sd-login.h>`. There is
no fake `libsystemd.pc`. Do not link two libraries that both export `sd_*`.

GNOME 49 dropped its built-in service manager, so session startup here is an
original launcher plus a private Dinit user graph. Overlays for Mutter, Shell,
Session and friends live under `packaging/freebsd/`. GNOME 51 retains the
shared launcher and adapter under their original GNOME 49 paths.

## What the daemon actually does

Selected `sd-login` calls over typed ConsoleKit D-Bus, plus a partial
`org.freedesktop.login1` Manager/Seat/Session: authenticated TakeControl,
device handoff, pause/resume, Seat.SwitchTo for the active controller. Power
and inhibit calls are allowed only for a non-root peer in `bsddd_power_group`
(default `operator`) with an active local ConsoleKit session, after PolicyKit
authorizes that peer's bus name. It will not steal an existing bus name. Private
bus checks cover descriptor transfer and controller cleanup. Kernel revocation
and locked suspend require separate integration checks.

## Contributing

Patches welcome. Please keep machine-identifying logs and credentials private.

The [website and package publisher](https://github.com/denislemire/bsd-cubed-website) live in a separate repository.
Building BSD³ requires only this checkout. For catalog updates, clone
[bsd-cubed-website](https://github.com/denislemire/bsd-cubed-website) alongside it and run
`python3.12 tools/catalog.py --website ../bsd-cubed-website` here.
Run the same command with `--check` to verify both repositories.
