# BSD³ working rules

- Keep project code C11 and BSD-2-Clause unless the maintainer approves a
  change. Prefer native FreeBSD facilities and small, explicit interfaces.
  Dependencies retain their own licenses. Do not copy GPL implementation code
  into BSD files.
- The deliverable must fit the FreeBSD ports framework. Preserve DESTDIR/PREFIX,
  package manifests, explicit dependencies and native FreeBSD build/test
  coverage.
- Do not call a stubbed method supported. Refuse unsupported privilege
  operations. Name ownership, allocation and error contracts and test the
  protocol boundary.
- For device control, authenticate the original D-Bus sender, enforce session
  membership and controller ownership, bind cleanup to connection death, and
  verify VT/device revoke/resume semantics. A privileged proxy loses the
  original caller identity at its backend; blindly forwarding control methods
  is unsafe.
- Keep recovery access and working desktop sessions intact. Use private buses
  and isolated build roots before integration. Record source revisions, patch
  sets, toolchain, boot environment and validation limits for real desktop
  trials.
- Keep identifying logs out of the tree (gitignored `captures/private/`).
  Commit reviewed excerpts only.
- Check exact tested source, final diff and `git diff --check`. Run meaningful
  tests. Record failures and corrections instead of rewriting the work as
  inevitable.
- Author/committer: Denis Lemire <denis@lemire.name>. Use configured
  cryptographic signing and DCO sign-off for commits. Do not disable signing
  to work around it.
- Update [docs/STATUS.md](docs/STATUS.md) when what actually runs on the
  laptop changes. Do not oversell a VM result as a desktop.
- Prefer disposable FreeBSD VMs for routine work. Do not install ad hoc
  tree-built packages on a working desktop; use a signed release asset.
- Prefer SSH scripts through explicit `/bin/sh -s`, with the script on stdin,
  when the remote account's login shell cannot safely parse multiline POSIX
  quoting. Use explicit `/usr/local/sbin/pkg`. FreeBSD `pkg add` has no `-n`
  dry-run option.
- Console true-color and btop work belong in a separate repository. This
  project handles session and device integration, not terminal color rendering.

## Package targets

Build every package, including standalone additions and revisions, for
FreeBSD 15 and 16 on both amd64 and aarch64. Require matching names,
versions, origins and source revisions across all four signed snapshots
before promotion. Retry failures individually and keep the previous
release live until the complete set passes.

## Package changelog

For every new package or revision, update the BSD³ changelog
in [bsd-cubed-website](https://github.com/denislemire/bsd-cubed-website) at
`public/changelog/index.html`. Clone it at `../bsd-cubed-website`,
open a companion change there and link it from the package PR. Group related builds by date,
newest first. Include the package version, FreeBSD ABI, user-visible
effect, source commit or PR, and any upgrade steps or testing limits.
Mark unpublished work as pending. Before marking a build published,
verify the signed catalogue and fetch the exact package through the
public URL. Link its repository configuration and checksums, deploy
the updated page, and verify https://bsd3.sh/changelog/ and its links.

Each port must maintain its own newest-first history in `docs/packages.json`.
For every new port, version, revision or change in availability, record the
date, exact package version, set, user-visible change, source and upgrade or
testing notes. Preserve older entries. Refresh the stock comparison from
the same pinned FreeBSD ports tree for all rows, including flavor and epoch.
Run `python3.12 tools/catalog.py --website ../bsd-cubed-website`, commit
the generated pages there and `docs/PACKAGES.md` here, then run
`python3.12 tools/catalog.py --website ../bsd-cubed-website --check`.
Keep hardware-specific add-ons outside every desktop metapackage.
