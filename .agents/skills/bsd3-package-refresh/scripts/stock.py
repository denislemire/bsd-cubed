#!/usr/bin/env python3.12
# SPDX-License-Identifier: BSD-2-Clause
"""Compare every catalog row against a clean FreeBSD ports revision."""
import argparse
import concurrent.futures
import datetime
import json
from pathlib import Path
import subprocess


def read(*cmd):
    return subprocess.check_output(cmd, text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('revision', help='full ports commit ID')
    parser.add_argument('--ports', type=Path, default=Path('/usr/ports'))
    parser.add_argument('--write', action='store_true', help='update website/packages.json')
    args = parser.parse_args()
    root = args.ports.resolve()
    git = ['git', '-C', root]
    catalog = Path('website/packages.json')
    data = json.loads(catalog.read_text())

    def verify():
        if read(*git, 'rev-parse', 'HEAD') != args.revision or read(*git, 'status', '--porcelain'):
            raise SystemExit('Use a clean checkout at the requested ports revision')

    def compare(item):
        name, row = item
        port = root / row['origin']
        if not (port / 'Makefile').is_file():
            return name, None
        command = ['make', '-C', port, f'PORTSDIR={root}']
        if name == 'webkit2-gtk_60':
            command.append('FLAVOR=60')
        if name.startswith('py312-'):
            command.append('FLAVOR=py312')
        package = read(*command, '-V', 'PKGNAME')
        if not package.startswith(name + '-'):
            raise ValueError(f'Check origin or flavor for {name} (got {package})')
        return name, package[len(name) + 1:]

    verify()
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        results = dict(pool.map(compare, data['packages'].items()))
    verify()
    for name, version in results.items():
        row = data['packages'][name]
        if row['stock'] != version:
            print(name, row['stock'], '->', version)
        row['stock'] = version
    print(f'Compared {len(results)} rows at {args.revision}')
    if args.write:
        data.update(ports=args.revision, as_of=datetime.date.today().isoformat())
        catalog.write_text(json.dumps(data, ensure_ascii=False, indent=2) + '\n')


if __name__ == '__main__':
    main()
