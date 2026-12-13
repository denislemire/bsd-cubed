# Airwave native review, 13 December 2026

The [native revision](https://github.com/denislemire/freebsd-airwave/tree/3df70f49e3090563183624b4bf352ec045cb4449)
is the source for the [FreeBSD port](../packaging/freebsd/freebsd-airwave).
The earlier Python release and the native build have different setup requirements.

The daemon checks the original system-bus sender with PolicyKit. The service
uses an ordinary account, compares raw SSID bytes and security modes, and
requests rollback on association failure. The GTK client distinguishes
association from IP configuration. Preserve those boundaries.

## Fixes worth making upstream

1. **Bound authorization and discovery.** In `src/service.c`, one global
   busy flag covers a PolicyKit request with a 120-second timeout and all
   supplicant work. The Shell refresh times out after ten seconds. A stalled
   prompt can block every refresh. Use noninteractive authorization for
   snapshots, cancel pending authorization on sender death and time the
   operation as a whole. Keep connection transactions serialized.
2. **Separate reading from restore.** The first authorized snapshot invokes
   `restore()`, which can add and enable saved networks. A user with only
   read access can therefore trigger a state change. Move restoration to an
   explicit service startup phase or a separately authorized operation.
   Test it with a read-only policy and an existing store.
3. **Handle interrupted recovery.** In `src/backend.c`, rollback ignores
   individual command failures. Report incomplete recovery without logging
   credentials. Test a lost control socket after selection, a failed save,
   and a restart with a partially restored store.
4. **Make account setup repeatable and strict.** The setup helper checks
   group membership and nonzero UID. Verify the intended home, login shell
   and primary group before reusing any existing account. Keep the socket
   directory owned by root and limit access to the service group.

## Local validation

The FreeBSD 16-CURRENT port built and passed its synthetic supplicant and
private-bus tests, manifest check and stage QA. GNOME Shell 51.1 rendered
the extension on a private headless compositor with synthetic networks
and completed disable and re-enable. The GTK test exercised escaped labels.
No live radio, real association, roaming, IP connectivity or service-account
migration was exercised.
