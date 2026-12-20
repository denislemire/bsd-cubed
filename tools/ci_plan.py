# SPDX-License-Identifier: BSD-2-Clause
"""Select CircleCI work before allocating a FreeBSD machine."""
import json
import os
from pathlib import Path
import subprocess


def route(targets, full, paths, available):
    if targets:
        names = targets.split()
        if full or not names or set(names) - available:
            raise ValueError('Use either a full build or names from the desktop and standalone plans')
        if {'bsd-cubed', 'consolekit2'}.intersection(names):
            raise ValueError('Use the native provider jobs')
        return {'native-tests': False}
    if full:
        return {'native-tests': False}
    if any(not path.startswith(('docs/', '.agents/', '.circleci/'))
           and path not in {'tools/ci_plan.py', 'tools/test-ci-plan.py'}
           and not path.endswith('.md') for path in paths):
        return {'native-tests': True}
    return {'checks-only': True}


def changed_paths():
    base = os.getenv('BASE_REVISION')
    if not base or base == '<nil>':
        base = 'HEAD^' if os.getenv('CIRCLE_BRANCH') == 'main' else 'origin/main...HEAD'
    cmd = ['git', 'diff', '--name-only', '--no-renames', '-z', base]
    if '...' not in base:
        cmd.append('HEAD')
    try:
        return subprocess.check_output(cmd, text=True).split('\0')[:-1]
    except subprocess.CalledProcessError:
        # An unavailable comparison must not silently suppress native coverage.
        return ['unknown']


if __name__ == '__main__':
    plan = Path('packaging/freebsd/gnome51/laptop.ports')
    names = {row.split('|')[0] for p in (plan, plan.with_name('standalone.ports')) for row in p.read_text().splitlines()}
    print(json.dumps(route(os.getenv('TARGETS', ''), os.getenv('FULL_BUILD') == 'true',
                           changed_paths(), names)))
