# SPDX-License-Identifier: BSD-2-Clause
"""Build selected ports or a full desktop and standalone set."""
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
rows = [line.split('|') for plan in ('laptop.ports', 'standalone.ports')
        for line in (recipes / 'gnome51' / plan).read_text().splitlines()]
targets = {r[0] for r in rows} if sys.argv[1] == '--all' else set(sys.argv[1].split())
if not targets or targets - {r[0] for r in rows}:
    sys.exit('Specify package names from the desktop or standalone plan')
if targets.intersection({'consolekit2', 'bsd-cubed'}) and not os.getenv('BSD3_PORTS_TEST_USER'):
    sys.exit('Use the native provider jobs for consolekit2 and bsd-cubed')


def run(*args, **kwargs):
    sp.run(args, check=True, **kwargs)


def read(*args):
    return sp.check_output(args, text=True).strip()


(out / 'provenance.txt').write_text('\n'.join([
    read('uname', '-srm'), read('freebsd-version', '-kru'), read('cc', '--version'),
    os.getenv('BSD3_REVISION') or read('git', 'rev-parse', 'HEAD'), read('git', '-C', ports, 'rev-parse', 'HEAD'),
    os.getenv('CIRCLE_BUILD_URL', read(pkg, 'config', 'ABI')), sys.argv[1], '']))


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
    if name == 'bsd-cubed':
        run(pkg, 'install', '-UyA', 'sudo', 'seatd', 'dbus', 'polkit', 'pkgconf', 'python312')
        run('env', 'BSD3_USERSESSION=yes', 'sh', 'tools/ci-port.sh')
        path = shutil.copy2(repo / 'dist/packages/All' / f'{name}-{version}.pkg', out / 'All')
        return install(row, path)
    if name == 'consolekit2':
        with (source / 'native-port.patch').open() as patch:
            run('patch', '-F0', '-d', port, stdin=patch)
        for file in source.glob('patch-*'):
            shutil.copy2(file, port / 'files')
    elif name in ('glib', 'ibus'):
        run('patch', '-F0', '-p1', '-d', port, '-i', source / 'port.patch')
    else:
        if port.exists():
            port.rename(ports / ('.stock-' + name))
        shutil.copytree(source, port)
    # The FreeBSD 16 ARM mirror still has the pre-rename py312-Babel.
    if name == 'valuta':
        available = read(pkg, 'rquery', '-aU', '%n').splitlines()
        if 'py312-babel' not in available and 'py312-Babel' in available:
            stock = stock.replace('py312-babel', 'py312-Babel')
            opts.append('BABEL_PKGNAME=Babel')
    missing = sorted(set((stock + ' ' + deps).split()) - set(read(pkg, 'query', '-a', '%n').splitlines()))
    if missing:
        run(pkg, 'install', '-UyA', *missing)
    make = ['make', '-C', port, 'BATCH=yes', 'USE_PACKAGE_DEPENDS_ONLY=yes',
            f'PACKAGES={out}', f'BSD3_SOURCE={repo}/src', f'BSD3_SERIES={recipes}/gnome51',
            f'MAKE_JOBS_NUMBER={min(os.cpu_count() or 1, 32)}', *opts]
    if os.getenv('BSD3_REVISION') and read(pkg, 'config', 'ABI') == 'FreeBSD:16:aarch64':
        # The stock ARM GStreamer plugins still track 1.28.9.
        if 'gstreamer1' in stock.split() and read(
                pkg, 'query', '%v', 'gstreamer1') == '1.28.9':
            make.append('_GST1_VERSION=1.28.9')
    filename = f'{name}-{version}'
    if read(*make, '-V', 'PKGNAME') != filename:
        sys.exit(f'Unexpected PKGNAME for {name}')
    log = out / (name + '.log')
    with log.open('w') as stream:
        if name == 'freebsd-airwave':
            # The daemon rejects root. Keep the test bus and simulated
            # supplicant under the disposable builder's unprivileged account.
            actor = os.environ['BSD3_PORTS_TEST_USER']
            run(*make, 'stage', stdout=stream, stderr=sp.STDOUT)
            work = Path(read(*make, '-V', 'WRKDIR')).resolve()
            if not work.is_relative_to(port) or work == port or read('id', '-u', actor) == '0':
                sys.exit('Expected a private port work directory and ordinary test account')
            run('chown', '-R', actor, work)
            run('sudo', '-H', '-u', actor, *make, 'test', stdout=stream, stderr=sp.STDOUT)
        tests = ['test'] if name in ('bsd3-wireguard', 'freebsd-bluewave') else []
        cmd = [*make, 'stage', *tests, 'check-plist', 'stage-qa', 'package']
        with sp.Popen(cmd, stdout=stream, stderr=sp.STDOUT) as proc:
            while proc.poll() is None:
                try:
                    proc.wait(timeout=60)
                except sp.TimeoutExpired:
                    print(name, read('tail', '-1', log)[:140], flush=True)
            if proc.returncode:
                run('tail', '-60', log)
                raise sp.CalledProcessError(proc.returncode, cmd)
    if name == 'gnome-keyring':
        stage = Path(read(*make, '-V', 'STAGEDIR'))
        for file in ('bin/gnome-keyring-daemon', 'lib/pam_gnome_keyring.so'):
            symbols = read('nm', '-D', stage / 'usr/local' / file)
            if not any(line.split('@')[0].endswith(' U sendmsg') for line in symbols.splitlines()):
                sys.exit(f'Missing FreeBSD credential sender in {file}')
        print('Verified FreeBSD credential sender in daemon and PAM module', flush=True)
    if name == 'gdm':
        src = Path(read(*make, '-V', 'WRKSRC'))
        run(sys.executable, 'tests/test-gdm51-graphics.py', src / 'daemon/gdm-local-display-factory.c')
    log.unlink()
    path = out / 'All' / (filename + '.pkg')
    install(row, path)
    run(*make, 'NOCLEANDEPENDS=yes', 'clean')


def install(row, path):
    name, version, origin = row[:3]
    if read(pkg, 'query', '-F', path, '%n|%v|%o') != f'{name}|{version}|{origin}':
        sys.exit(f'Incorrect manifest for {name}')
    run(pkg, 'add', '-Af', path)
    run(pkg, 'lock', '-qy', name)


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
