# SPDX-License-Identifier: BSD-2-Clause
"""Build the laptop ports on an isolated FreeBSD CircleCI machine."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys
import tempfile

repo = Path(__file__).resolve().parents[1]
recipes = repo / 'packaging/freebsd'
# Fields: package, version, origin, recipe, overlay deps, upstream deps, make options.
rows = [line.split('|') for line in (recipes/'gnome51/laptop.ports').read_text().splitlines()]
revision = 'a8538d16cf9235f4b9d04c18356a8e73167810b3'
major = os.environ['BSD3_MAJOR']
if major not in ('15', '16'):
    sys.exit('Expected FreeBSD 15 or 16')
out = repo / 'dist' / ('FreeBSD'+major)
jobs = min(24, int(os.sysconf('SC_NPROCESSORS_ONLN')))
# Only complete builds enter CircleCI artifact storage. Keep partial packages
# beside the artifact directory on the disposable executor.
packages = out.with_name('.packages-' + major)
logs = out / 'logs'


def capture(*args):
    return sp.check_output(args, text=True).strip()


def prepare(root, ports):
    sp.run(['sh', 'tools/ci-ports-tree.sh', ports, revision], check=True)
    for name, version, origin, recipe, *_ in rows:
        target = ports / origin
        source = recipes / recipe
        if name == 'consolekit2':
            sp.run(['patch', '-F0', '-p0', '-d', target, '-i', source/'native-port.patch'], check=True)
            for patch in source.glob('patch-*'):
                shutil.copy2(patch, target/'files')
        elif name in ('glib', 'ibus'):
            patch = (source/'port.patch').read_text()
            if name == 'glib':
                patch = patch.replace('@@ -1,5 +1,5 @@', '@@ -1,6 +1,5 @@', 1)
                patch = patch.replace('+DISTVERSION=', '-PORTREVISION=\t1\n+DISTVERSION=', 1)
            if name == 'ibus':
                # The pinned ports tree already carries revision 2.
                patch = patch[patch.index('--- /dev/null'):]
            sp.run(['patch', '-F0', '-p1', '-d', target], input=patch, text=True, check=True)
        else:
            if target.exists():
                target.rename(root / ('stock-' + name))
            shutil.copytree(source, target)
        if name == 'bsd-cubed':
            dist = 'bsd-cubed-0.2.0-alpha3'
            archive = root/'distfiles'/(dist+'.tar.gz')
            sp.run(['git', 'archive', '--prefix='+dist+'/', '-o', archive, 'HEAD'], check=True)
            digest = hashlib.sha256(archive.read_bytes()).hexdigest()
            (target/'distinfo').write_text(f'SHA256 ({archive.name}) = {digest}\nSIZE ({archive.name}) = {archive.stat().st_size}\n')


def build(root, ports, row):
    name, version, origin, recipe, deps, stock, *opts = row
    port = ports / origin
    make = ['make', '-C', port, 'BATCH=yes', f'PORTSDIR={ports}',
            f'DISTDIR={root}/distfiles', f'WRKDIRPREFIX={root}/work',
            f'PACKAGES={packages}', f'BSD3_SOURCE={repo}/src',
            f'BSD3_SERIES={recipes}/gnome51', 'USE_PACKAGE_DEPENDS_ONLY=yes',
            f'MAKE_JOBS_NUMBER={jobs}', *opts]
    log = logs / (name+'.log')
    with log.open('w') as stream:
        def run(*args):
            sp.run(args, stdout=stream, stderr=sp.STDOUT, check=True)
        missing = sorted(set(stock.split()) - set(capture('pkg', 'query', '-a', '%n').splitlines()))
        if missing:
            run('pkg', 'install', '-UyNA', *missing)
        run(*make, 'package')
        path = packages/'All'/f'{name}-{version}.pkg'
        actual = capture('pkg', 'query', '-F', path, '%n|%v|%o|%q')
        if actual not in [f'{name}|{version}|{origin}|FreeBSD:{major}:{arch}' for arch in ('amd64','*')]:
            raise ValueError(actual)
        run('pkg', 'add', '-Af', path)
        run('pkg', 'lock', '-qy', name)
        run(*make, 'NOCLEANDEPENDS=yes', 'clean')
    return actual


def main():
    if os.environ.get('CIRCLECI') != 'true' or os.getuid() or capture('pkg','config','ABI') != f'FreeBSD:{major}:amd64':
        sys.exit('Requires an matching isolated FreeBSD amd64 CircleCI builder')
    root = Path(tempfile.mkdtemp(dir='/var/tmp'))
    ports = root/'ports'
    for d in [packages/'All', logs, root/'distfiles']:
        d.mkdir(parents=True, exist_ok=True)
    (out/'provenance.txt').write_text('\n'.join([capture('uname','-a'), capture('uname','-KU'),
                                               capture('git','rev-parse','HEAD'), revision])+'\n')
    prepare(root, ports)
    done = set()
    for row in rows:
        name = row[0]
        missing = set(row[4].split()) - done
        if missing:
            print('BLOCKED', name, sorted(missing), flush=True)
            continue
        print('Building', name, flush=True)
        try:
            result = build(root, ports, row)
        except (sp.CalledProcessError, ValueError) as error:
            print('FAILED', name, error, flush=True)
            sp.run(['tail','-30',logs/(name+'.log')])
            continue
        done.add(name)
        with (out/'built.txt').open('a') as manifest:
            print(result, file=manifest)
        print('BUILT', result, flush=True)
    if len(done) != len(rows):
        sys.exit(f'{len(done)}/{len(rows)} packages built')
    sp.run(['pkg','repo', packages], check=True)
    with (out/'SHA256SUMS').open('w') as checksums:
        for path in sorted((packages/'All').glob('*.pkg')):
            print(capture('sha256','-q',path), ' ', path.relative_to(packages), file=checksums)
    packages.rename(out / 'packages')


if __name__ == '__main__':
    main()
