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
if targets.intersection({'consolekit2', 'bsd-cubed'}):
    sys.exit('Use the native provider jobs for consolekit2 and bsd-cubed')


def run(*args, **kwargs):
    sp.run(args, check=True, **kwargs)


def read(*args):
    return sp.check_output(args, text=True).strip()


(out / 'provenance.txt').write_text('\n'.join([
    read('uname', '-srm'), read('freebsd-version', '-kru'), read('cc', '--version'),
    read('git', 'rev-parse', 'HEAD'), read('git', '-C', ports, 'rev-parse', 'HEAD'),
    os.environ['CIRCLE_BUILD_URL'], sys.argv[1], '']))


def build_desktop(row):
    # Providers are built in parallel. Verify their versions against the
    # plan here, then check the signed set and solve it before promotion.
    name, version, origin, recipe, deps, *_ = row
    plan = {item[0]: item for item in rows}
    make = ['make', '-C', recipes / recipe, f'PACKAGES={out}', 'BATCH=yes', 'NO_DEPENDS=yes']
    expected = set()
    providers = out / 'providers'
    with providers.open('w') as stream:
        for dep in read(*make, '-V', 'RUN_DEPENDS').split():
            key, location = dep.split(':')
            provider, minimum = key.split('>=')
            _, actual, port, *_ = plan[provider]
            if port != location.split('@')[0] or read(pkg, 'version', '-t', actual, minimum) not in ('=', '>'):
                sys.exit(f'Unsatisfied dependency: {dep}')
            expected.add(f'{provider}|{actual}|{port}')
            print(f'"{provider}": {{origin: "{port}", version: "{actual}"}}', file=stream)
    if {item.split('|')[0] for item in expected} != set(deps.split()):
        sys.exit('Desktop dependency list differs from laptop.ports')
    run(*make, f'ACTUAL-PACKAGE-DEPENDS=cat {providers}', 'package', 'check-plist', 'stage-qa')
    path = out / 'All' / f'{name}-{version}.pkg'
    if set(read(pkg, 'query', '-F', path, '%dn|%dv|%do').splitlines()) != expected:
        sys.exit('Incorrect desktop manifest')
    print(f'Checked {len(expected)} desktop providers')


def build(row):
    name, version, origin, recipe, deps, stock, *opts = row
    print(f'Building {name}-{version}', flush=True)
    if name == 'bsd3-gnome51-desktop':
        return build_desktop(row)
    port = ports / origin
    source = recipes / recipe
    if name in ('glib', 'ibus'):
        run('patch', '-F0', '-p1', '-d', port, '-i', source / 'port.patch')
    else:
        if port.exists():
            port.rename(ports / ('.stock-' + name))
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
    log = out / (name + '.log')
    with log.open('w') as stream:
        cmd = [*make, 'stage', 'check-plist', 'stage-qa', 'package']
        with sp.Popen(cmd, stdout=stream, stderr=sp.STDOUT) as proc:
            while proc.poll() is None:
                try:
                    proc.wait(timeout=60)
                except sp.TimeoutExpired:
                    print(name, read('tail', '-1', log)[:140], flush=True)
            if proc.returncode:
                run('tail', '-60', log)
                raise sp.CalledProcessError(proc.returncode, cmd)
    log.unlink()
    path = out / 'All' / (filename + '.pkg')
    if read(pkg, 'query', '-F', path, '%n|%v|%o') != f'{name}|{version}|{origin}':
        sys.exit(f'Incorrect manifest for {name}')
    run(pkg, 'add', '-Af', path)
    run(pkg, 'lock', '-qy', name)
    run(*make, 'NOCLEANDEPENDS=yes', 'clean')

# Preserve successful artifacts and report all independent failures.
failed = set()
for row in rows:
    name = row[0]
    if name not in targets:
        continue
    blocked = failed.intersection(row[4].split())
    if blocked:
        print(f'Skipping {name} after failure of {sorted(blocked)}', flush=True)
        failed.add(name)
        continue
    try:
        build(row)
        print(f'Verified {name}-{row[1]}', flush=True)
    except sp.CalledProcessError as exc:
        failed.add(name)
        print(f'Failed {name}: {exc}', flush=True)
if failed:
    sys.exit('Incomplete: ' + ' '.join(sorted(failed)))
