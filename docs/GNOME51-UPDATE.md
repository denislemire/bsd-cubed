# GNOME 51.2 maintenance release

## Release builds

Build the complete desktop and standalone plans from one committed tree
for FreeBSD 15 and 16, each on amd64 and aarch64. Run
`python3.12 tools/build-matrix.py` from a clean checkout. Configure SSH
aliases `bsd3-15-amd64`, `bsd3-16-amd64`, `bsd3-15-aarch64` and
`bsd3-16-aarch64` for four fresh, disposable root SSH targets. Check
their host keys first. These hosts must have no existing ports checkout.
The script installs build tools, configures latest, creates a test user,
builds the pinned ports in dependency order and collects each successful
job in `dist/matrix/<revision>/<major>-<arch>/`. Keep credentials and
the signing key off all four machines. Preserve distfiles and the exact
recipe archive for signing before terminating the builders.

Check all four logs and inventories before release. The existing CircleCI
jobs cover selected amd64 rebuilds and diagnostics only. The legacy subset
job does not produce a public release.

## Building an individual port

On a branch containing the updated recipe, update its version in
`packaging/freebsd/gnome51/laptop.ports` and add pending release notes
and package history. Trigger a CircleCI pipeline with these parameters.

```json
{"update-packages":"nautilus","update-abi":"both"}
```

Use exact package names separated by spaces. Select `15` or `16` for a
single ABI retry. Each job uses a disposable `freebsd.pkg-large-demand`
machine with the matching signed desktop snapshot and FreeBSD latest.
Selected ports build in plan order. Include any providers that must change
together. Build ConsoleKit and BSD³ in their native provider jobs.
Standalone add-ons have their own recipes outside this plan.

Collect the packages and provenance under the job's **Artifacts** tab.
A failed batch can contain partial results. Check each port's completion,
origin, ABI, version and source revision before accepting an artifact.
Build the desktop metaport when its requirements change. The metaport
checks declared dependencies against the plan, so also check its manifest
against the finished repository.

## Releasing a snapshot

Signing and promotion are separate operator steps. Keep the repository
key off CI. Verify the previous signed catalogue and package checksums.
Replace only the approved packages. Include matching sources, checksums
and per-job provenance. Run `../bsd-cubed-website/repository.py prepare` for each ABI.
Check the signed catalogue, solve the upgrade in an isolated package
database and test the upgrade in a clone. Check public downloads before
switching the release manifests. Update the CI baseline, website history,
handbook and generated tables with the published snapshot IDs.

## Bluewave 0.1.0, 22 December 2026

The [release source](https://github.com/denislemire/bsd-cubed/tree/311032b96f7d88d6cf53034e230da9fa0e76085e)
adds an optional Bluetooth menu and GTK settings app. CircleCI jobs 579
and 583 built the amd64 packages. Native Graviton builders used the same
port and ports revision for FreeBSD 15 and 16 aarch64. The other 121
packages retain their previous checksums. The [changelog](https://bsd3.sh/changelog/#bluewave)
links to the signed repositories, setup and hardware testing limits.

## Image Viewer and Glycin, 20 December 2026

The [release source](https://github.com/denislemire/bsd-cubed/tree/634de3692198ca173e09417d36bbe3d743abcc10)
builds glycin-2.2.6_1 and loupe-51.2_1 with a shared FreeBSD patch.
Loupe embeds its own Glycin loader. Update both recipes together.
CircleCI jobs 559 and 560 built amd64. Native Graviton builders ran the
same recipes on FreeBSD 15 and 16 aarch64. Both used the Rust ports
pin in tools/ci-update.sh. The other 119 package checksums match each
previous snapshot. Fresh and upgrade plans selected both revisions.

Run `timeout 60 python3.12 tests/test-image-loaders.py` with PyGObject,
ImageMagick, libheif and libjxl installed. The test uses generated files
and checks repeated SVG rendering, including rejection of oversized
requests. The [changelog](https://bsd3.sh/changelog/#image-formats)
links to the four signed configurations.

## GNOME Session 51.0_3, 20 December 2026

Only gnome-session changed. The GNOME 51 port compiles the adapter
from the [release source](https://github.com/denislemire/bsd-cubed/tree/34630bebcfcbe1ed67a4d7bcef4876ec2a822b3b).
CircleCI jobs 541 and 542 built amd64. Native Graviton builders used
the same recipe and ports revision for aarch64. The other 120 package
checksums matched each preceding snapshot. Fresh and upgrade plans
selected 51.0_3 for all four targets. See the
[changelog](https://bsd3.sh/changelog/#resume-menu) for upgrade steps.

## Suspend and AirWave, 20 December 2026

[Release source](https://github.com/denislemire/bsd-cubed/tree/e42b0db9ec8b71806c0bacad86eca74708b857ee)
includes gnome-session-51.0_2, gnome-settings-daemon-51.1_2 and the
optional freebsd-airwave-0.1.0.a4_3. The other 118 package checksums
matched the previous signed snapshots. The first CI plan rejected the
pending standalone revision. The corrected plan accepts either package
list and validates the standalone recipe against its newest history entry.
Both amd64 and aarch64 builds used the same pinned ports tree.
See [the changelog](https://bsd3.sh/changelog/#suspend-airwave) for
upgrade instructions and testing limits.

## GNOME Keyring 51.1_1, 20 December 2026

Signed builds for FreeBSD 15 and 16 on amd64 and aarch64 restore the
FreeBSD credential exchange between the PAM login daemon and the desktop.
Test a full logout and login. Only the login collection with a matching
password unlocks automatically. No user files are renamed by the package.

CircleCI jobs 509 and 510 built amd64. Disposable Graviton hosts built
aarch64 from the [same revision](https://github.com/denislemire/bsd-cubed/tree/7cac3c4a7116418ebf81f9d128a7913e5165349d).
Both the daemon and PAM module import sendmsg on all four targets.
The other 120 package checksums match the preceding signed snapshots.
Fresh installs and upgrades selected 51.1_1. Fetching the desktop and
standalone packages found zero conflicts on all four targets.
The packaged FreeBSD 16 amd64 daemon passed a private D-Bus test with
a disposable encrypted keyring. The laptop login trial also included
a separate collection migration. Other targets need graphical testing.

## 20 December 2026

GDM 51.2_1 is the only changed package in each 121-package snapshot.
The [four builds](https://github.com/denislemire/bsd-cubed/tree/b0add92d46d60ddd48757cc0494dd7578708f5e9)
used the same source and ports pin. CircleCI jobs 493 and 494 built
amd64. Two disposable Graviton hosts built aarch64 against the previous
signed ARM snapshots and FreeBSD latest. The graphics regression test
ran on the patched source in all four jobs. The first staging attempt
used paths with colons that pkg could not open as file URLs. Staging
with hyphenated paths passed signature and fetch verification.

The FreeBSD 16 amd64 dependency plan used userland 1600033 to match
FreeBSD latest. A copy of the laptop package database selected only
GDM for upgrade. See the [release notes](https://bsd3.sh/changelog/#gdm-graphics)
for the installation instructions and limits of the login trial.

## 19 December 2026

Native aarch64 builds on two disposable Graviton VMs used 15.2-RELEASE
and 16.0-CURRENT with Clang 21.1.8. The 121 packages per release match
the signed amd64 names, origins and versions from 17 December. The ARM
source archives include each build's overlay patch and Cargo framework.
The builds started from 71c76221783cb7066c6ec426838166f380e85083.
The four-host command captures the fixes from the individual retries.
The first release used the two existing amd64 snapshots and two new
ARM snapshots. The combined command has not run on all four hosts yet.

GLib tests failed an implicit character conversion. WebKit needed
FreeBSD instruction cache handling and ELF relocations in its ARM64
assembler. JavaScriptCore passed an arithmetic smoke test on both VMs.
Three Python recipes listed the same files twice. Graphs needed to load
ctypes before SciPy to select the base libgcc_s. On 16, the mirror had
older Automake, GStreamer and Babel packages. We built Automake from
the pinned tree and matched the installed GStreamer version and Babel
package name. Airwave rejected tests run as root. The unprivileged
private-bus tests passed. Stage QA identified missing library declarations
in Airwave, and gmarkdown required cmark-gfm.

The release checks cover signed catalogue downloads, matching checksums
and clean dependency plans against FreeBSD latest. No physical ARM login,
graphics, Wi-Fi or upgrade trial was performed. See the
[ARM release notes](https://bsd3.sh/changelog/#arm64).

## 17 December 2026

The merge build failed on GLib flavor checks in job 405. Recursive make
looked for `/usr/ports/Mk/bsd.port.mk` while the tree was elsewhere.
The GNOME job now checks out its own pin at the default path. Separate
VT job 402 returned EIO from `sd_pid_get_session(0)` after registration.
ConsoleKit logged a failed environment lookup. Recovery passed. The cause
of the lookup failure remains open. The targeted builds do not exercise
that VT test or the complete clean build.

The maintenance builds used FreeBSD 15.2-RELEASE and 16.0-CURRENT
amd64 with Clang 21.1.8. The comparison and default build tree is
`233a38c3718e2e2b6a03719ae1e886d56c4ef614`. Glycin and Loupe used
`a8538d16cf9235f4b9d04c18356a8e73167810b3` for compatibility with
packaged Rust 1.99.1. Check each snapshot's provenance for job-specific
pins and patch revisions. The first attempts exposed changed shared
library names, help translations, documentation and wheel manifests.
Retries corrected these, the FreeBSD mount check and missing build
dependencies. WebKit builds were restarted after checking the library
version against upstream. The FreeBSD 16 portal passed private-bus
PNG and AVIF tests including invalid descriptor cases.

## CircleCI routing

The setup workflow runs catalogue and routing checks on the shared EHWS
runner. Documentation, site and routing changes continue to a Node test.
Native changes retain the FreeBSD medium test job. No push automatically
requests the AWS package machines. The separate legacy parameter
`build-gnome51-packages` explicitly requests the older GNOME subset and
publishes to the internal catalogue on main. Keep it false for updates.
The release operator can use the repository skill `$bsd3-package-refresh`
for a single port, a full refresh or a staged laptop upgrade.

## Release checks

Both live catalogues resolved the desktop and GDM with FreeBSD latest
in an isolated fresh-install preview (469 packages each). For 16-CURRENT
that preview required the laptop's 1600033 userland value because stock
ports had moved ahead of the 1600031 builder. All 121 public packages per
ABI matched their checksums. A cached 404 for the recipes archive cleared
before the final readback. The FreeBSD 16 clone upgraded 27 packages with
zero conflicts and retained the other 1,523 entries. Dependency, file,
schema and selected dynamic linking checks passed. Schema compilation
warned about deprecated paths. See [desktop status](STATUS.md) for limits.
