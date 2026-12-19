---
name: bsd3-package-refresh
description: Audit BSD³ FreeBSD packages against upstream releases and ports, refresh a single port or rebuild the desktop set in CircleCI, publish signed Cloudflare snapshots, and test pkg upgrades in a boot environment.
---

Work from the repository root. Read AGENTS.md and ../bsd-cubed-website/README.md.
Distinguish an audit, a rebuild, publication and a laptop trial. Act only
within the requested scope. Treat a reboot as a separate disruptive action
and honor explicit timing instructions.

## Identify the actual baseline

* Check remote main and the release branch. Preserve local edits. Resolve
  each supported ABI through https://bsd3.sh/api/releases?major=15 and
  the equivalent endpoint for 16. Compare with docs/packages.json and
  tools/ci-update.sh. Resolve discrepancies before choosing build inputs.
* Use isolated pkg databases and caches with the matching ABI and OSVERSION.
  Verify the key against the existing trusted fingerprint, update the signed
  catalogue and compare its names, origins, versions and checksums with the
  plan in packaging/freebsd/gnome51/laptop.ports and the standalone rows.
  Inventory optional builds separately, including Electron. Check both ABIs
  independently. The laptop may have locked or locally modified packages.
* For each included origin check upstream stable release indexes, NEWS,
  security advisories and source tags for its supported series. Check GNOME
  modules individually. Distinguish compatible fixes, major transitions,
  stock-only revisions and reverse dependencies needing an ABI rebuild.
  Compare versions with /usr/local/sbin/pkg version -t, retaining epochs.
  Report missing evidence and any deferred transitions.
* For a clean, trusted ports checkout run
  `python3.12 .agents/skills/bsd3-package-refresh/scripts/stock.py REVISION`.
  Supply the full commit and optionally `--ports PATH`. Review new or absent
  origins and flavor mismatches. Use `--write` to refresh all stock rows.
  This comparison does not establish upstream freshness.

## Build and collect

Update source pins, distinfo including Cargo inputs, patches, dependency
versions, plists, plan and desktop requirements as needed. Bump PORTREVISION
when changed binaries need to supersede an unchanged upstream version.
Add pending histories and regenerate pages before pushing signed changes.

Read .circleci/config.yml and .circleci/continue-config.yml. A normal push
does not request AWS builds. For a selected update use CircleCI pipeline
parameters such as `{"update-packages":"nautilus","update-abi":"16"}`.
Use space-separated names for batches and `both` for dual ABI. Use the
project's existing AWS classes and consult ehws-infra for available images
and runner capacity. Track pipeline IDs, jobs, artifacts and failures.
Retry only the affected jobs after diagnosing the failure.

For a full refresh enumerate every plan row and every signed standalone
package. Rebuild native providers with their dedicated recipes and tests.
Process consumers in dependency order against the new providers. In a
single update job earlier successful ports are installed locally. Separate
jobs start from the published baseline. Stage a verified intermediate
repository or use a clean builder for dependencies crossing job boundaries.
Handle standalone recipes separately. The legacy build-gnome51-packages
job covers a subset and may publish internally on main. It cannot establish
dual-ABI coverage. Reconcile the complete expected inventory before signing.

Verify stage, check-plist, stage-qa, manifest, runtime libraries and native
tests for each accepted artifact. Check the recipe and shared inputs at
the job revision against the release revision. Review failures even when
artifacts exist. Verify actual provider versions against the desktop
manifest. Record exceptions, ports pins and toolchains per job.

## Publish and test

* Assemble one input directory per ABI with packages/All, SHA256SUMS,
  provenance.txt and sources including bsd-cubed-recipes.tar.gz and
  matching upstream archives. For incremental releases preserve unchanged
  verified packages byte for byte. Keep signing keys outside CI and staging.
* Follow ../bsd-cubed-website/README.md for ../bsd-cubed-website/repository.py prepare. Use unique
  immutable snapshot IDs. Test fresh installation plans with FreeBSD latest
  and BSD3 enabled using `pkg install -n bsd3-gnome51-desktop gdm`. Test
  upgrades against a private copy of the previous package database.
  Investigate OSVERSION mismatches without bypassing them on the laptop.
* For authorized publication use the repository publisher with Cloudflare
  R2 credentials. It promotes the manifest last. For staged client testing
  before promotion, upload immutable objects separately and verify via
  pkg.bsd3.sh. Never overwrite conflicting bytes. Verify each public package
  and source against its checksum, the trusted key and both signed catalogues.
  Stop on a changed baseline, signature failure or unexplained mismatch.
  Verify both live API responses. Keep prior snapshots available for rollback.
* Update the CI baseline, histories, release links and handbook. Regenerate
  with `python3.12 tools/catalog.py --website ../bsd-cubed-website`, then run `python3.12 tools/catalog.py --website ../bsd-cubed-website
  --check --plan packaging/freebsd/gnome51/laptop.ports` and
  `node ../bsd-cubed-website/test-releases.mjs`. Deploy and verify live links, filtered
  row striping and optional packages. Follow AGENTS.md for commits and PRs.
* For a laptop trial record bectl list, package versions, locks, local
  customizations and shared datasets. Before upgrading GDM compare
  /usr/local/share/gdm/bsd3-services/gnome-shell with the packaged launcher.
  Preserve any local greeter overlay by reapplying its environment setting
  to the new command after verifying the new package. Check the graph with
  dinitcheck and load the theme resources as the greeter account. Clone with bectl create and mount
  privately. Ensure /usr/local and /var/db/pkg belong to the clone.
  Use `/usr/local/sbin/pkg -c "$mount" -o HANDLE_RC_SCRIPTS=false` for all
  clone operations. Install the verified configuration, update BSD3 and
  review the targeted upgrade preview. Unlock only approved targets with
  guaranteed restoration. Stop on unexpected removals or replacements.
  Verify dependencies, checksums, schemas, runtime linking, restored locks
  and custom Console files and presets. Unmount, preserve the original
  default and use bectl activate -t for a trial boot when authorized.
  Record the tested boundary in docs/STATUS.md. Confirm actual login,
  locking, VT recovery and hardware separately after boot.
