# Desktop package refresh, 29 December 2026

[Package PR #68](https://github.com/denislemire/bsd-cubed/pull/68) and
[website PR #14](https://github.com/denislemire/bsd-cubed-website/pull/14)
cover GLib 2.90.3,2, bsdisks 0.42, Forge Sparks 1.1.0 and WebKitGTK 2.54.6
for API 6.0. See the [GLib release notes](https://download.gnome.org/sources/glib/2.90/glib-2.90.3.news)
for the security fixes.

## Build inputs and recovery

All four targets used recipe revision
`1a589f6a887bee7bfaf39a20aa44e787e8e7ef58`, FreeBSD ports
`233a38c3718e2e2b6a03719ae1e886d56c4ef614` and Clang 21.1.8.
The [comparison table](PACKAGES.md) uses a separate, newer ports checkout
at `60b67820ec3189e84757634a80175e7f45b95b1f`.

| Target | Builder | Package FreeBSD_version |
| --- | --- | --- |
| 15.2-RELEASE amd64 | [CircleCI 653](https://circle.ehws.generic.business/gh/denislemire/bsd-cubed/653) | 1502000 |
| 15.2-RELEASE aarch64 | Temporary Graviton builder | 1502000 |
| 16-CURRENT amd64 | [CircleCI 654](https://circle.ehws.generic.business/gh/denislemire/bsd-cubed/654) | 1600031 |
| 16-CURRENT aarch64 | Temporary Graviton builder | 1600034 |

The ARM builders ran the CI scripts with the matching ARM repositories.
A reboot of the control host interrupted the FreeBSD 16 ARM session.
WebKit finished compiling. We repeated staging, plist, QA and packaging
in the retained work directory, verified and installed the result on the
builder, then built bsdisks and Forge Sparks. The locally resumed uploads
verified existing files before reuse.

The first Forge Sparks stage exposed a new resource bundle and five
translations. The corrected port emits JavaScript offline with TypeScript
7.0.2, skips development type checking and uses a relative launcher.
GLib passed five focused Meson suites on the local FreeBSD 16 amd64
bootstrap and default builds, with 210 subtests per build.

## Upgrade checks and limits

The signed inventories contain 130 packages each. The 126 unchanged
archives match their previous checksums. Isolated pkg checks selected the
four updates on fresh installations and in upgrade previews registering
both a subset and all 130 prior manifests. The desktop, GDM and four
targets passed download and conflict checks on each ABI.

FreeBSD 16 aarch64 requires userland 1600034 or newer. The first preview
used the running kernel value 1600033 and correctly rejected the packages.
The repeat used the builder's actual userland and pkg OSVERSION of
1600034. Check `uname -U` before upgrading. Keep the previous snapshot if
the base system is older.

On that target, both the previous and candidate repositories reproduce
a separate Valuta installation failure. Its unchanged manifest requires
`py312-Babel` while FreeBSD latest supplies `py312-babel`. The desktop
and the four updated packages do not require Valuta.

An unbooted FreeBSD 16 amd64 laptop clone received only the four signed
upgrades from job 654. Package checksums, dependencies, shared libraries
and GLib schemas passed offline checks. All package locks and automatic
flags matched the original inventory. The GDM and Console files checked
before and after the upgrade matched. The boot selection did not change.
Login, physical disk mounting and interactive applications remain untested.
