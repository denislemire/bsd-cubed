# Controller lifetime

Authorization uses D-Bus GetConnectionCredentials for the
original frontend unique sender, then ConsoleKit's session UID and PID-to-session
mapping. The peer must both own and belong to the requested session. Missing
credentials fail closed. When available, ProcessFD guards against PID reuse.
Without it a PID can be recycled during identity lookup. Forced takeover is unsupported, even for root.

Every controller has a dedicated authenticated backend bus connection. That
connection's unique sender is what ConsoleKit owns and releases. Sharing the
daemon's normal backend connection would merge independent frontend lifetimes;
blindly forwarding as the daemon would incorrectly substitute its credentials.

Capture the ConsoleKit unique name before authorization, verify it is still the
owner after authorization, and address control calls to that unique name. If it
vanishes, calls cannot silently reach a replacement service. ConsoleKit name loss
invalidates tracked controllers. Frontend name loss closes only that controller's
backend connection; a failed explicit release also drops stale local ownership.

A SessionRemoved signal from the tracked ConsoleKit owner also closes the
matching controller connection. See [device handoff](device-handoff.md) for
membership checks during acquisition and resume. The port installs its
system bus policy and a disabled rc service running as `_bsddd`.

The test bus uses an explicit private Unix-socket configuration so it does not
inherit a host's launchd configuration. macOS dbus-daemon cannot report peer PIDs;
there the authorization-dependent groups are skipped and a separate test verifies
that missing credentials produce AccessDenied rather than a UID-only fallback.
All credential-dependent tests must run on the FreeBSD VM executor.

Native FreeBSD CI build 6 at 80ad99a ran the new ownership/failure tests twice:
once directly and once through the ports test target. Seven groups passed; the
Mac-only missing-PID negative test was skipped because FreeBSD provides peer PIDs.
The Mac ran five applicable groups and skipped the three peer-PID-dependent
groups. No root/backend device access or actual VT switching was claimed.
