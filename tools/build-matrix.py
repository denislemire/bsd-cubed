#!/usr/bin/env python3.12
# SPDX-License-Identifier: BSD-2-Clause
"""Build the complete release on four disposable SSH hosts."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess as sp
import sys
import tarfile
import tempfile

TARGETS = ('15-amd64', '16-amd64', '15-aarch64', '16-aarch64')


def build(target, archive_path, out):
    major, arch = target.split('-')
    host = 'bsd3-' + target
    directory = out / target
    directory.mkdir()
    with (directory / 'build.log').open('wb') as log:
        def remote(command, **kwargs):
            sp.run(['ssh', '-oBatchMode=yes', host, command], check=True,
                   stderr=log, **kwargs)

        with archive_path.open('rb') as stream:
            remote('mkdir /root/bsd3 && tar -C /root/bsd3 -xzf -',
                   stdin=stream, stdout=log)
        remote(f'cd /root/bsd3 && sh tools/build-clean.sh {major} {arch} {out.name}', stdout=log)
        with (directory / 'artifacts.tar').open('wb') as stream:
            remote('cd /root/bsd3 && tar cf - dist/update dist/*.tar.gz '
                   '-C /usr/ports distfiles', stdout=stream)
        with tarfile.open(directory / 'artifacts.tar') as archive:
            archive.extractall(directory, filter='data')
    print(f'Completed {target}', flush=True)


def main():
    out = Path('dist/matrix') / sp.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip()
    if sp.check_output(['git', 'status', '--porcelain']):
        sys.exit('Commit the exact build inputs first')
    out.mkdir(parents=True)
    with tempfile.TemporaryDirectory() as temp, ThreadPoolExecutor(max_workers=4) as pool:
        archive_path = Path(temp) / 'source.tar.gz'
        sp.run(['git', 'archive', '--format=tar.gz', '-o', archive_path, out.name], check=True)
        jobs = {target: pool.submit(build, target, archive_path, out) for target in TARGETS}
        failed = [target for target, job in jobs.items() if job.exception()]
    if failed:
        sys.exit(f'Incomplete builds {failed}. See {out}/*/build.log')


if __name__ == '__main__':
    main()
