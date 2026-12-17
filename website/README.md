# bsd3.sh

`public/` contains the homepage, handbook, and releases page. Edit those
files in this repository. The Worker in `src/worker.mjs` serves the
release manifests from R2. The default `/api/releases` and `?major=15`
read `releases.json`. The query `?major=16` reads `releases-16.json`.
Run `node website/test-releases.mjs` from the project root to test routing.

## Deploy the site

Use Node.js 24.22.3 and the lockfile. The Cloudflare Worker build needs a
platform supported by workerd. The Cloudflare account CLI and deployment
of a prebuilt artifact also work on the FreeBSD host.

1. Enable R2 in the Cloudflare account that owns `bsd3.sh`. Create the
   Standard bucket `bsd3-packages` and attach `pkg.bsd3.sh` as its R2
   custom domain. Keep the managed R2 development URL disabled.
2. Sign in with `npx cf auth login --no-browser` after `npm ci`. Run
   `npm run build` and `npx cf deploy --prebuilt --dry-run` on the
   supported build machine. Deploy with `npx cf deploy --prebuilt`.
   The Worker configuration attaches the apex domain.
3. To deploy site changes from GitHub, connect `denislemire/bsd-cubed`
   in Workers Builds for the `bsd3-sh` Worker. Set the root directory
   to `website`, production branch to `main`, watch path to
   `website/**`, build command to `npm run build`, and deploy command
   to `npx cf deploy --prebuilt`. Set the build Node version to 24.22.3
   if the runner doesn't pick up `.node-version`.

## Publish a package snapshot

Use the completed `dist/gnome51` output from the FreeBSD build job,
including `packages/All/`, `SHA256SUMS`, `provenance.txt`,
and `sources/`. Use the actual CI build number and full source revision
from that build. Preserve its original package and source files.

Run the publisher on FreeBSD with Python 3.12+, OpenSSL, pkg, and
AWS CLI v2. Keep a dedicated RSA package-signing key in the release
signer's secret store. Materialize a restricted copy outside the source
checkout and staging directories for the signing step. Reuse this signing
identity across snapshots so installed clients can keep trusting it.

```sh
python3.12 website/repository.py prepare /path/to/dist/gnome51 /path/to/staged-release \
  --abi FreeBSD:15:amd64 --snapshot FULL_GIT_REVISION-CI_BUILD_NUMBER --signing-key /secure/path/repository.pem
```

Prepare a separate output directory with `--abi FreeBSD:16:amd64` for
the CURRENT build. The two manifests have independent promotion steps.

Rehearse package selection in a clean matching FreeBSD environment
with the stock dependency repository enabled. Qualify the package set
and test install, login, upgrade and boot-environment rollback before
promoting it as a public preview.

Use an R2 Object Read & Write credential scoped to `bsd3-packages`,
provided through the release runner's AWS credential profile or secret
manager. Use a dedicated profile so the upload cannot pick up unrelated
AWS credentials.

```sh
AWS_PROFILE=bsd3-r2 python3.12 website/repository.py publish /path/to/staged-release \
  --account CLOUDFLARE_ACCOUNT_ID
```

The uploader writes immutable objects, verifies the public HTTPS catalog
with a clean pkg client, and publishes the site manifest last. A retry can
reuse objects with matching digests. Old clients retain their pinned
snapshot URLs, so retain any snapshot still in use. Use a new build
number for changed bytes.

## Package catalog

Edit `website/packages.json` and the dated release notes together. The table uses the newest
non-pending version, or the newest pending entry for a new port. A pending
successor appears first on the individual changelog. Give it a `section`
matching its release note anchor. Give each new
entry the date, version including revision and epoch, distribution set, and
a specific note about what changed and how to upgrade. Keep older entries.
Reference the exact source revisions for each ABI. The initial inventory
uses both GNOME 51 build manifests, the public desktop catalog and the
installed FreeBSD 16 package list. A local installation alone says nothing
about public availability.

For stock versions run `make -C "$PORTSDIR/$origin" PORTSDIR="$PORTSDIR" -V PKGNAME`
with any applicable flavor (for example `FLAVOR=60` for WebKitGTK). Check
the package name before removing its prefix. Record null only for an absent
origin. Record the tree revision and comparison date.

From the repository root, run `python3.12 tools/catalog.py` and
`python3.12 tools/catalog.py --check`. To compare the complete set with a
build checkout add `--plan path/to/packaging/freebsd/gnome51/laptop.ports`
for each ABI. Optional ports are tracked outside that manifest. Check in
the generated HTML and Markdown so the catalog also works without JavaScript.
