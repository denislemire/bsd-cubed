# SPDX-License-Identifier: BSD-2-Clause
"""Build selected laptop.ports rows against a signed desktop snapshot."""
from pathlib import Path
import os
import shutil
import subprocess as sp
import sys

repo = Path.cwd()
ports = Path('/usr/ports')
recipes = repo / 'packaging/freebsd'
out = repo / 'dist/update'
pkg = '/usr/local/sbin/pkg'
rows = [line.split('|') for line in (recipes / 'gnome51/laptop.ports').read_text().splitlines()]
targets = set(sys.argv[1].split())
if not targets or targets - {r[0] for r in rows}:
    sys.exit('Specify package names from laptop.ports')


def run(*args, **kwargs):
    sp.run(args, check=True, **kwargs)


def read(*args):
    return sp.check_output(args, text=True).strip()


(out / 'provenance.txt').write_text('\n'.join([
    read('uname', '-a'), read('freebsd-version', '-kru'), read('cc', '--version'),
    read('git', 'rev-parse', 'HEAD'), read('git', '-C', ports, 'rev-parse', 'HEAD'),
    os.environ['CIRCLE_BUILD_URL'], sys.argv[1], '']))
for name, version, origin, recipe, deps, stock, *opts in rows:
    if name not in targets:
        continue
    print(f'Building {name}-{version}', flush=True)
    port = ports / origin
    source = recipes / recipe
    if name in ('glib', 'ibus'):
        run('patch', '-F0', '-p1', '-d', port, '-i', source / 'port.patch')
    else:
        if port.exists():
            port.rename(ports.parent / ('stock-' + name))
        shutil.copytree(source, port)
    missing = sorted(set((stock + ' ' + deps).split()) - set(read(pkg, 'query', '-a', '%n').splitlines()))
    if missing:
        run(pkg, 'install', '-UyA', *missing)
    make = ['make', '-C', port, 'BATCH=yes', 'USE_PACKAGE_DEPENDS_ONLY=yes',
            f'PACKAGES={out}', f'BSD3_SOURCE={repo}/src', f'BSD3_SERIES={recipes}/gnome51',
            'MAKE_JOBS_NUMBER=32', *opts]
    filename = f'{name}-{version}'
    if read(*make, '-V', 'PKGNAME') != filename:
        sys.exit(f'Unexpected PKGNAME for {name}')
    run(*make, 'stage', 'check-plist', 'stage-qa', 'package')
    path = out / 'All' / (filename + '.pkg')
    if read(pkg, 'query', '-F', path, '%n|%v|%o') != f'{name}|{version}|{origin}':
        sys.exit(f'Incorrect manifest for {name}')
    run(pkg, 'add', '-Af', path)
    run(pkg, 'lock', '-qy', name)
    run(*make, 'NOCLEANDEPENDS=yes', 'clean')
