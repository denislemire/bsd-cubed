#!/usr/bin/env python3.12
# SPDX-License-Identifier: BSD-2-Clause
"""Exercise the installed or staged portal without touching the desktop."""
import os
from pathlib import Path
import resource
import subprocess
import sys
import tempfile
import time

from gi.repository import Gio, GLib

DEST = 'org.freedesktop.portal.Desktop'
BACKEND = 'org.freedesktop.impl.portal.desktop.mock'
OBJECT = '/org/freedesktop/portal/desktop'
XML = """<node><interface name="org.freedesktop.impl.portal.Wallpaper">
<method name="SetWallpaperURI">
<arg type="o" direction="in"/><arg type="s" direction="in"/>
<arg type="s" direction="in"/><arg type="s" direction="in"/>
<arg type="a{sv}" direction="in"/><arg type="u" direction="out"/>
</method></interface></node>"""


def probe(bus, fd, expected):
    responses = []
    watch = bus.signal_subscribe(None, 'org.freedesktop.portal.Request',
        'Response', None, None, 0, lambda *args: responses.append(args[5].unpack()[0]))
    try:
        fds = Gio.UnixFDList.new()
        opts = {'show-preview': GLib.Variant('b', True),
                'set-on': GLib.Variant('s', 'background')}
        bus.call_with_unix_fd_list_sync(DEST, OBJECT,
            'org.freedesktop.portal.Wallpaper', 'SetWallpaperFile',
            GLib.Variant('(sha{sv})', ('', fds.append(fd), opts)),
            None, 0, 5000, fds, None)
        wait_until(lambda: responses)
        if responses != [expected]:
            raise RuntimeError(f'expected response {expected}, got {responses}')
    finally:
        bus.signal_unsubscribe(watch)
        os.close(fd)


def wait_until(ready):
    deadline = time.monotonic() + 10
    while not ready():
        if time.monotonic() > deadline:
            raise TimeoutError('private portal did not respond')
        GLib.MainContext.default().iteration(False)
        time.sleep(0.01)


def run(directory, portal, files):
    bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    calls = []

    def accept(connection, sender, obj, interface, method, args, invocation):
        calls.append(args.unpack()[3:])
        invocation.return_value(GLib.Variant('(u)', (0,)))

    info = Gio.DBusNodeInfo.new_for_xml(XML)
    bus.register_object(OBJECT, info.interfaces[0], accept, None, None)
    bus.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus',
        'org.freedesktop.DBus', 'RequestName', GLib.Variant('(su)', (BACKEND, 0)),
        None, 0, 5000, None)
    (directory / 'mock.portal').write_text(
        f'[portal]\nDBusName={BACKEND}\nUseIn=gnome\nInterfaces='
        'org.freedesktop.impl.portal.Wallpaper;org.freedesktop.impl.portal.Access;\n')
    (directory / 'portals.conf').write_text('[preferred]\ndefault=mock;\n')
    processes = []
    try:
        for binary in ('/usr/local/libexec/xdg-permission-store', portal):
            processes.append(subprocess.Popen([binary]))
        owners = []
        Gio.bus_watch_name_on_connection(bus, DEST, 0, lambda *a: owners.append(True), None)
        wait_until(lambda: owners)
        for image in files:
            probe(bus, os.open(image, os.O_PATH), 0)
            uri, options = calls.pop()
            if uri != image.as_uri() or not options.get('show-preview'):
                raise RuntimeError('backend received the wrong URI')
        sample = directory / 'test image'
        sample.write_bytes(b'test')
        probe(bus, os.open(sample, os.O_RDONLY), 0)
        if calls.pop()[0] != sample.as_uri():
            raise RuntimeError('regular descriptor URI mismatch')
        fd = os.open(sample, os.O_PATH)
        sample.unlink()
        sample.write_bytes(b'replacement')
        probe(bus, fd, 2)
        probe(bus, os.open(sample, os.O_WRONLY), 2)
        sample.chmod(0)
        probe(bus, os.open(sample, os.O_PATH), 2)
        if calls:
            raise RuntimeError('invalid request reached the backend')
        print('PASS: native file URI handoff and rejected stale, write-only and unreadable files')
    finally:
        for process in reversed(processes):
            process.terminate()
            process.wait(timeout=5)


if __name__ == '__main__':
    if len(sys.argv) < 3 or os.getuid() == 0:
        sys.exit('Run as a regular user with a portal executable and image path(s)')
    if os.environ.get('BSD3_PRIVATE_PORTAL') != 'yes':
        with tempfile.TemporaryDirectory(dir='/tmp') as root:
            env = dict(PATH=os.environ['PATH'], HOME=root, XDG_RUNTIME_DIR=root,
                       XDG_DESKTOP_PORTAL_DIR=root, GSETTINGS_BACKEND='memory',
                       XDG_CURRENT_DESKTOP='GNOME', BSD3_PRIVATE_PORTAL='yes')
            subprocess.run(['dbus-run-session', '--config-file=' +
                str(Path(__file__).resolve().with_name('dbus.conf')), '--',
                sys.executable, *sys.argv], env=env, check=True)
    else:
        if not Path.home().is_relative_to('/tmp') or os.environ.get('XDG_DESKTOP_PORTAL_DIR') != str(Path.home()):
            sys.exit('Private test directory required')
        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        os.environ['DBUS_SYSTEM_BUS_ADDRESS'] = os.environ['DBUS_SESSION_BUS_ADDRESS']
        run(Path.home(), sys.argv[1], [Path(f).resolve(strict=True) for f in sys.argv[2:]])
