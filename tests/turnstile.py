# SPDX-License-Identifier: BSD-2-Clause
"""Exercise a disposable, offline FreeBSD root. See docs/turnstile.md."""
from pathlib import Path
import subprocess as sp
import sys
import time

root = Path(sys.argv[1]).resolve()
user = sys.argv[2]
if root == Path('/') or not (root / 'usr/local/etc/pam.d/turnstile-test').is_file():
    sys.exit('Expected a prepared offline root')
base = root / 'var/run/turnstiled'
sessions = base / 'sessions'
cmd = ['/usr/sbin/chroot', str(root)]
clients = []


def wait_for(predicate):
    for _ in range(100):
        if predicate():
            return
        time.sleep(0.05)
    raise RuntimeError('Turnstile state transition timed out')


def login():
    proc = sp.Popen(cmd + ['/tmp/ts-login', user], stdin=sp.PIPE, stdout=sp.PIPE)
    clients.append(proc)
    if proc.stdout.readline() != b'ready\n':
        raise RuntimeError('PAM login failed')
    return proc


def sockets():
    return list(base.glob('*/srv.*/control'))


sock = base / 'control.sock'
previous = sock.stat().st_ctime_ns if sock.exists() else None
daemon = sp.Popen(cmd + ['/usr/local/bin/turnstiled'])
try:
    wait_for(lambda: sock.is_socket() and sock.stat().st_ctime_ns != previous
             and daemon.poll() is None)
    first = login()
    control, = sockets()
    uid = int(control.parent.parent.name)
    assert uid and control.is_socket() and control.stat().st_uid == uid
    assert (base / 'control.sock').stat().st_mode & 0o077 == 0
    second = login()
    assert sockets() == [control] and len(list(sessions.iterdir())) == 2
    first.kill()
    first.wait()
    wait_for(lambda: len(list(sessions.iterdir())) == 1)
    assert sockets() == [control]
    sp.run(cmd + ['/usr/local/sbin/dinitctl', '--socket-path',
                  '/' + str(control.relative_to(root)), 'is-started', 'boot'],
           timeout=5, check=True)
    second.stdin.close()
    assert second.wait(timeout=5) == 0
    wait_for(lambda: not sockets() and not list(sessions.iterdir()))
    print('PASS shared Dinit, client death, final logout, environment isolation')
finally:
    for proc in clients:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
    daemon.terminate()
    try:
        daemon.wait(timeout=10)
    except sp.TimeoutExpired:
        daemon.kill()
        daemon.wait()
        raise
