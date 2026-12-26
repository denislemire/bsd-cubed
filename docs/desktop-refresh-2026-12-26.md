# GNOME desktop refresh, 26 December 2026

[Package PR #62](https://github.com/denislemire/bsd-cubed/pull/62) includes
the seatd backend from #57 and Turnstile from #58. [Website PR #12](https://github.com/denislemire/bsd-cubed-website/pull/12)
includes the architecture diagram and upgrade notes. See the
[session architecture](architecture.md) before changing a device backend
or enabling additional PAM services.

## Inputs and corrections

* Ports tree `233a38c3718e2e2b6a03719ae1e886d56c4ef614`, FreeBSD 15.2-RELEASE
  and 16-CURRENT, Clang 21.1.8. The release recipe revision is
  `46885a329f2cd55c03cfae9f742a528c1a197f17`.
* Showtime needed an updated gettext patch. Scanner dropped a schema
  helper. The first app builds exposed changed desktop IDs, translations,
  missing Glycin dependencies and the renamed Manuals schema.
  FreeBSD ships Foundry 1.0.1. The Manuals patch guards the newer
  documentation bundle end-of-life badge. Flatpak SDK downloads stay off.
* The first amd64 jobs 623 and 624 and the two Graviton builds at
  `581889131488f1f4de3efde86540f662b0fda7b2` produced ten packages per
  target. Extension Manager and Manuals requested lowercase appstream.
  Correcting the package name to AppStream changed only those two plan
  rows and documentation. Jobs 630 and 631 and isolated ARM retries
  supplied the missing two packages. On ARM, restoring the stock port
  directories before the retry avoided a second overlay rename.
* The four signed inventories each contain 130 packages, including 118
  unchanged archives carried from the preceding release. Each snapshot
  records the original and retry build revisions in provenance.txt.

## Tested boundaries

All four isolated pkg databases selected the requested versions on a new
installation and in an upgrade preview with the preceding 122 package
manifests registered. The desktop alone pulled in neither Turnstile nor
the fingerprint service. The FreeBSD 16 amd64 local Shell QA run resolved
private libraries against the installed Shell. A staged library path
resolved them from the build, and the disposable builders checked the
package dependencies independently.

The private-bus tests covered controller loss, seatd events, distinct
same-UID logins and service shutdown. On both FreeBSD ARM builders the
offline PAM test verified a shared Dinit manager, abrupt client death,
last logout and isolation of the session environment. GDM routing rejected
non-local fingerprint requests and program sessions in a separate local
test of the worker selection code.

The [laptop trial](STATUS.md) used separate native binaries. These package
tests do not establish hardware reader compatibility, scanner operation,
real VT return or suspend on the release builds. No working desktop was
upgraded. Test in a separate boot environment and retain a recovery console.

## Publication checks

Cloudflare throttled parallel uploads. The retry used one request schedule
across the four targets and skipped objects already verified by checksum.
Each public catalogue passed signature validation and a full package fetch.
Fresh desktop and optional package integrity checks on disposable FreeBSD
hosts reported zero conflicts for both architectures on both releases.
