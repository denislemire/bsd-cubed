#!/usr/bin/env python3
"""Prepare a signed BSD³ snapshot from a GNOME 51 package set and publish it to R2."""

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tempfile
from urllib.parse import quote
from urllib.request import Request, urlopen

BASES = {
    'FreeBSD:15:amd64': r'15[.]\d+-(?:STABLE|RELEASE(?:-p\d+)?)',
    'FreeBSD:16:amd64': r'16[.]\d+-CURRENT',
}
ORIGIN = 'https://pkg.bsd3.sh'
BUCKET = 'bsd3-packages'
SNAPSHOT = re.compile(r'[0-9a-f]{40}-[1-9][0-9]*')
SHA256 = re.compile(r'[0-9a-f]{64}')
REQUIRED_PACKAGES = {'bsd3-gnome51-desktop', 'bsd-cubed', 'gdm', 'gnome-shell', 'mutter'}
CATALOG = {'meta', 'meta.conf', 'data.pkg', 'packagesite.pkg'}
RELEASE_FILES = CATALOG | {'bsd3.pub', 'BSD3.conf', 'provenance.txt', 'SHA256SUMS', 'sources.json'}


def run(*args, **kwargs):
    return subprocess.run(args, check=True, text=True, **kwargs).stdout


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def regular_files(directory):
    if not directory.is_dir() or directory.is_symlink():
        raise ValueError(f'Expected a directory at {directory}')
    paths = []
    for path in sorted(directory.rglob('*')):
        if path.is_symlink() or not (path.is_file() or path.is_dir()):
            raise ValueError(f'Unsupported file type at {path}')
        if path.is_file():
            paths.append(path)
    return paths


def package_checksums(report):
    result = {}
    for line in report.read_text().splitlines():
        sha, name = line.split(maxsplit=1)
        name = name.removeprefix('./').removeprefix('All/')
        if not SHA256.fullmatch(sha) or not re.fullmatch(r'[A-Za-z0-9_.+,-]+\.pkg', name) or name in result:
            raise ValueError(f'Invalid package checksum row in {report.name}')
        result[name] = sha
    return result


def manifest_key(abi):
    if abi not in BASES:
        raise ValueError('Unsupported package ABI')
    return 'releases.json' if abi == 'FreeBSD:15:amd64' else 'releases-16.json'


def snapshot_url(snapshot, abi):
    return f'{ORIGIN}/{abi}/gnome51/snapshots/{snapshot}'


def repo_config(url, public_key):
    return (
        'BSD3: {\n'
        f'  url: "{url}",\n'
        '  enabled: yes,\n  priority: 10,\n  signature_type: "PUBKEY",\n'
        f'  pubkey: "{public_key}"\n'
        '}\n'
    )


def verify_catalog(url, snapshot_dir, abi):
    # Simulate the exact target userland in a private, fetch-only pkg database.
    versions = set()
    for package in (snapshot_dir / 'All').glob('*.pkg'):
        annotations = run('pkg', 'query', '-F', str(package), '%At=%Av', capture_output=True)
        for line in annotations.splitlines():
            if line.startswith('FreeBSD_version='):
                versions.add(int(line.split('=', 1)[1]))
    if not versions or any(v // 100000 != int(abi.split(':')[1]) for v in versions):
        raise ValueError('Missing or mismatched FreeBSD package version')
    with tempfile.TemporaryDirectory(prefix='bsd3-client-') as directory:
        client = Path(directory)
        repos = client / 'repos'
        repos.mkdir()
        public_key = client / 'bsd3.pub'
        shutil.copyfile(snapshot_dir / 'bsd3.pub', public_key)
        (repos / 'BSD3.conf').write_text(repo_config(url, public_key))
        (client / 'db').mkdir()
        pkg = ('pkg', '-o', f'ABI={abi}', '-o', f'OSVERSION={max(versions)}',
               '-o', 'INSTALL_AS_USER=yes', '-o', f'PKG_DBDIR={client / "db"}',
               '-o', f'PKG_CACHEDIR={client / "cache"}', '-R', str(repos))
        run(*pkg, 'update', '-fr', 'BSD3')
        names = set(run(*pkg, 'rquery', '-aU', '-r', 'BSD3', '%n', capture_output=True).splitlines())
        if not REQUIRED_PACKAGES <= names:
            raise ValueError('The signed catalog is missing part of the GNOME 51 desktop')
        fetched = client / 'fetch'
        run(*pkg, 'fetch', '-Uy', '-r', 'BSD3', '-o', str(fetched), 'bsd3-gnome51-desktop')
        package, = fetched.rglob('bsd3-gnome51-desktop-*.pkg')
        if digest(package) != digest(snapshot_dir / 'All' / package.name):
            raise ValueError('The fetched metapackage does not match the staged package')


def prepare(args):
    if not SNAPSHOT.fullmatch(args.snapshot):
        raise ValueError('Snapshot must be the full Git revision followed by a unique numeric build identifier')
    if args.output.exists():
        raise ValueError(f'Output already exists: {args.output}')

    ci = args.input.resolve()
    key = args.signing_key.resolve()
    if key.is_relative_to(ci) or key.is_relative_to(args.output.resolve()):
        raise ValueError('Keep the private signing key outside the build input and release output')
    if key.stat().st_mode & 0o077:
        raise ValueError('The private signing key must be readable only by its owner')
    provenance = (ci / 'provenance.txt').read_text().splitlines()
    if not provenance or args.snapshot.split('-')[0] not in provenance:
        raise ValueError('The source revision does not match the recorded source provenance')
    abi = args.abi
    if provenance[0].startswith('FreeBSD ') and len(provenance[0].split()) >= 3:
        provenance[0] = provenance[0].split()[2]
    if not re.fullmatch(BASES[abi], provenance[0]):
        raise ValueError(f'Build base does not match {abi}')

    sources = regular_files(ci / 'sources')
    if not (ci / 'sources' / 'bsd-cubed-recipes.tar.gz').is_file() or len(sources) < 2:
        raise ValueError('The matching source bundle is incomplete')
    packages = regular_files(ci / 'packages' / 'All')
    expected = package_checksums(ci / 'SHA256SUMS')
    if len(expected) != len(packages) or set(expected) != {path.name for path in packages}:
        raise ValueError('The package set does not match the input checksum report')

    with tempfile.TemporaryDirectory(prefix='bsd3-stage-', dir=args.output.parent) as temporary:
        stage = Path(temporary) / 'release'
        snapshot = stage / args.snapshot
        (snapshot / 'All').mkdir(parents=True)
        names = set()
        for path in packages:
            target = snapshot / 'All' / path.name
            shutil.copyfile(path, target)
            if digest(target) != expected[path.name]:
                raise ValueError(f'Input checksum mismatch: {path.name}')
            name, version, package_abi = run('pkg', 'query', '-F', str(target), '%n %v %q', capture_output=True).split()
            if package_abi not in {abi, abi.removesuffix('amd64') + '*'} or name in names:
                raise ValueError(f'Unexpected ABI or duplicate package: {path.name}')
            if name in {'bsd3-gnome51-desktop', 'gdm', 'gnome-shell', 'mutter'} and not version.startswith('51.'):
                raise ValueError(f'Expected GNOME 51 package: {path.name}')
            names.add(name)
        if not REQUIRED_PACKAGES <= names:
            raise ValueError('The input lacks one or more GNOME 51 desktop packages')

        run('pkg', 'repo', '.', f'rsa:{key}', cwd=snapshot)
        if not all((snapshot / name).is_file() for name in CATALOG):
            raise ValueError('pkg did not generate the expected signed catalogs')

        public_key = snapshot / 'bsd3.pub'
        run('openssl', 'pkey', '-in', str(key), '-pubout', '-out', str(public_key))
        (snapshot / 'BSD3.conf').write_text(repo_config(snapshot_url(args.snapshot, abi), '/usr/local/etc/pkg/keys/bsd3.pub'))
        for name in ('provenance.txt', 'SHA256SUMS'):
            shutil.copyfile(ci / name, snapshot / name)

        source_index = []
        for path in sources:
            target = snapshot / path.relative_to(ci)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)
            relative = target.relative_to(snapshot).as_posix()
            source_index.append({'file': relative, 'url': f'{snapshot_url(args.snapshot, abi)}/{quote(relative)}', 'sha256': digest(target)})
        (snapshot / 'sources.json').write_text(json.dumps(source_index, indent=2) + '\n')
        (stage / 'releases.json').write_text(json.dumps({'release': {
            'abi': abi,
            'kind': args.kind,
            'base': provenance[0],
            'snapshot': args.snapshot,
            'keySha256': digest(public_key),
        }}, indent=2) + '\n')
        verify_catalog(snapshot.as_uri(), snapshot, abi)
        stage.rename(args.output)
    print(f'Prepared signed snapshot at {args.output / args.snapshot}')


def r2(account, operation, *args):
    return subprocess.run(
        ('aws', '--region', 'auto', '--endpoint-url', f'https://{account}.r2.cloudflarestorage.com',
         's3api', operation, '--bucket', BUCKET, *args),
        capture_output=True, text=True,
        env={**os.environ, 'AWS_PAGER': '', 'AWS_REQUEST_CHECKSUM_CALCULATION': 'when_required'},
    )


def head(account, key):
    result = r2(account, 'head-object', '--key', key)
    if result.returncode == 0:
        return json.loads(result.stdout)
    if not re.search(r'\((?:404|NotFound|NoSuchKey)\)', result.stderr):
        raise ValueError(f'Could not read the R2 object {key}: {result.stderr.strip()}')
    return None


def put(account, path, key, cache, condition, sha, *, content_type='application/octet-stream'):
    return r2(account, 'put-object', '--key', key, '--body', str(path),
              '--content-type', content_type, '--cache-control', cache,
              '--metadata', f'sha256={sha}', *condition)


def publish(args):
    if not re.fullmatch(r'[0-9a-f]{32}', args.account):
        raise ValueError('Expected a Cloudflare account ID')
    manifest = args.output / 'releases.json'
    release = json.loads(manifest.read_text())['release']
    identifier = release['snapshot']
    abi = release['abi']
    index = manifest_key(abi)
    if not SNAPSHOT.fullmatch(identifier):
        raise ValueError('Invalid release manifest')
    snapshot = args.output / identifier
    paths = {path.relative_to(snapshot).as_posix(): path for path in regular_files(snapshot)}
    expected = package_checksums(snapshot / 'SHA256SUMS')
    if not all((snapshot / name).is_file() for name in RELEASE_FILES):
        raise ValueError('The staged snapshot is incomplete')
    if digest(snapshot / 'bsd3.pub') != release['keySha256']:
        raise ValueError('The staged public key does not match the release manifest')
    if (snapshot / 'BSD3.conf').read_text() != repo_config(snapshot_url(identifier, abi), '/usr/local/etc/pkg/keys/bsd3.pub'):
        raise ValueError('The staged package configuration does not match the snapshot')
    sources = json.loads((snapshot / 'sources.json').read_text())
    source_checksums = {}
    for entry in sources:
        name = PurePosixPath(entry['file'])
        if len(name.parts) < 2 or name.parts[0] != 'sources' or '..' in name.parts:
            raise ValueError('The source index contains an unexpected path')
        source_checksums[name.as_posix()] = entry['sha256']
    checksums = {f'All/{name}': sha for name, sha in expected.items()} | source_checksums
    if set(paths) != RELEASE_FILES | checksums.keys():
        raise ValueError('The staged snapshot has missing or unexpected files')
    for relative, expected_sha in checksums.items():
        if digest(paths[relative]) != expected_sha:
            raise ValueError(f'The staged object does not match its checksum: {relative}')
    verify_catalog(snapshot.resolve().as_uri(), snapshot, abi)

    previous = head(args.account, index)
    for relative, path in paths.items():
        key = f'{abi}/gnome51/snapshots/{identifier}/{relative}'
        sha = checksums.get(relative) or digest(path)
        content_type = 'application/json' if path.suffix == '.json' else 'application/octet-stream'
        result = put(args.account, path, key, 'public, max-age=31536000, immutable',
                     ('--if-none-match', '*'), sha, content_type=content_type)
        if result.returncode:
            existing = head(args.account, key)
            if not existing or existing['ContentLength'] != path.stat().st_size or existing.get('Metadata', {}).get('sha256') != sha:
                raise ValueError(f'Could not upload immutable object {key}: {result.stderr.strip()}')

    url = snapshot_url(identifier, abi)
    for name in ('bsd3.pub', 'BSD3.conf', 'sources.json', 'SHA256SUMS'):
        request = Request(f'{url}/{name}', headers={'User-Agent': 'BSD3 release verifier/1.0'})
        with urlopen(request, timeout=30) as response:
            if response.read() != (snapshot / name).read_bytes():
                raise ValueError(f'Public snapshot verification failed for {name}')
    verify_catalog(url, snapshot, abi)

    condition = ('--if-match', previous['ETag']) if previous else ('--if-none-match', '*')
    result = put(args.account, manifest, index, 'no-store', condition, digest(manifest),
                 content_type='application/json')
    if result.returncode:
        raise ValueError(f'Could not promote release manifest: {result.stderr.strip()}')
    print(f'Published {url}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True)
    stage = commands.add_parser('prepare')
    stage.add_argument('input', type=Path, help='package and source directory in dist/gnome51 format')
    stage.add_argument('output', type=Path, help='new output directory')
    stage.add_argument('--abi', choices=BASES, default='FreeBSD:15:amd64')
    stage.add_argument('--snapshot', required=True, help='full Git revision and unique numeric build identifier')
    stage.add_argument('--kind', choices=('ci', 'laptop-preview'), default='ci')
    stage.add_argument('--signing-key', required=True, type=Path)
    stage.set_defaults(action=prepare)

    deploy = commands.add_parser('publish')
    deploy.add_argument('output', type=Path, help='previously prepared release directory')
    deploy.add_argument('--account', required=True, help='Cloudflare account ID')
    deploy.set_defaults(action=publish)
    args = parser.parse_args()
    try:
        args.action(args)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'{error}\n')


if __name__ == '__main__':
    main()
