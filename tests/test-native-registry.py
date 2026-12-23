#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Two actual FreeBSD/Dinit trees on a private bus. Only devices are simulated."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

import dbus

ROOT = Path(__file__).resolve().parents[1]
NAME = "org.bsd3.NativeLab"
PATH = "/org/freedesktop/login1"
LOGIN = "org.freedesktop.login1"
DENIED = "org.freedesktop.DBus.Error.AccessDenied"
ADDRESS = os.environ["DBUS_SESSION_BUS_ADDRESS"]


def connect():
    return dbus.bus.BusConnection(ADDRESS)


def call(bus, method, sig="", args=(), path=PATH, iface=LOGIN + ".Manager"):
    return bus.call_blocking(NAME, path, iface, method, sig, args, timeout=4)


def refuses(name, *args, **kwargs):
    try:
        call(*args, **kwargs)
    except dbus.DBusException as exc:
        assert exc.get_dbus_name() == name, exc
    else:
        raise AssertionError(f"unexpected success: {args[1]}")


def wait_for(check):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        if check():
            return
        time.sleep(.04)
    raise AssertionError("native session lifecycle timed out")


def session(bus, path, method, sig="", args=()):
    return call(bus, method, sig, args, path, LOGIN + ".Session")


def service():
    bus = connect()
    path = call(bus, "GetSessionByPID", "u", (0,))
    assert call(bus, "GetSessionByPID", "u", (os.getpid(),)) == path
    assert os.environ["XDG_SESSION_ID"] == path.split("/")[-1]
    assert os.environ["XDG_VTNR"] == os.environ["BSD3_LAB_VT"]
    assert "XDG_SESSION_COOKIE" not in os.environ
    subprocess.run([ROOT / "test-native-registry-client", path.split("/")[-1]],
                   check=True, timeout=6)
    props = call(bus, "GetAll", "s", (LOGIN + ".Session",), path,
                 "org.freedesktop.DBus.Properties")
    active = os.environ["BSD3_LAB_VT"] == "10"
    assert bool(props["Active"]) == active
    assert props["State"] == ("active" if active else "online")
    assert props["Seat"] == ("seat0", PATH + "/seat/seat0")
    assert path == PATH + "/session/" + props["Id"]
    assert call(bus, "GetSession", "s", (props["Id"],)) == path
    control = ("TakeControl", "b", (False,), path, LOGIN + ".Session")
    refuses(DENIED, bus, "TakeControl", "b", (True,), path, LOGIN + ".Session")
    if active:
        first = connect()
        call(first, *control)
        refuses(LOGIN + ".SessionBusy", bus, *control)
        refuses(DENIED, bus, "TakeDevice", "uu", (0, 1), path, LOGIN + ".Session")
        refuses(DENIED, first, "TakeDevice", "uu", (0, 2), path, LOGIN + ".Session")
        refuses("org.freedesktop.DBus.Error.NotSupported", first, "SwitchTo",
                "u", (9,), PATH + "/seat/seat0", LOGIN + ".Seat")
        fd, paused = session(first, path, "TakeDevice", "uu", (0, 1))
        with os.fdopen(fd.take(), "rb") as stream:
            assert not paused and stream.read(1) == b"T"
        first.close()  # Controller death must not unregister its supervisor.
        def reclaim():
            try:
                call(bus, *control)
                return True
            except dbus.DBusException as exc:
                assert exc.get_dbus_name() == LOGIN + ".SessionBusy", exc
                return False
        wait_for(reclaim)
        session(bus, path, "ReleaseControl")
    else:
        refuses(DENIED, bus, *control)
        foreign = os.environ["FOREIGN_SESSION"]
        refuses(DENIED, bus, "TakeControl", "b", (False,), foreign, LOGIN + ".Session")
    marker = Path(os.environ["XDG_RUNTIME_DIR"]) / "ready"
    marker.write_text(f"{os.getpid()} {path}\n")
    while True:
        time.sleep(1)


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=6)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            raise


def run(base, daemon):
    bus = connect()
    wait_for(lambda: bus.name_has_owner(NAME))
    assert not bus.name_has_owner("org.freedesktop.ConsoleKit")
    assert not bus.name_has_owner(LOGIN)
    assert call(bus, "ListSessions") == []
    assert call(bus, "ListSeats") == [("seat0", PATH + "/seat/seat0")]
    assert call(bus, "CanSuspend") == "na"
    refuses("org.freedesktop.DBus.Error.NotSupported", bus, "Suspend", "b", (False,))
    refuses("org.freedesktop.DBus.Error.NotSupported", bus, "Inhibit", "ssss",
            ("sleep", "test", "test", "block"))
    refuses(LOGIN + ".NoSuchSession", bus, "GetSessionByPID", "u", (0,))
    refuses(DENIED, bus, "Register", "u", (10,), PATH, NAME + ".Registry")
    service_dir = base / "services"
    service_dir.mkdir()
    (service_dir / "probe").write_text(
        f"type = process\ncommand = {sys.executable} {Path(__file__).resolve()} service\n"
        "restart = no\nstop-timeout = 1\n")
    children = []

    def launch(label, vt, foreign=""):
        runtime = base / label
        runtime.mkdir(mode=0o700)
        env = dict(os.environ, XDG_RUNTIME_DIR=str(runtime), BSD3_LAB_VT=str(vt),
                   FOREIGN_SESSION=str(foreign), XDG_SESSION_ID="forged",
                   XDG_SESSION_COOKIE="forged")
        proc = subprocess.Popen([ROOT / "bsd3-native-user-session", service_dir, "probe"],
                                env=env)
        children.append(proc)
        return proc, runtime / "ready"

    try:
        first, one = launch("one", 10)
        wait_for(lambda: one.exists() and one.stat().st_size)
        pid, path = one.read_text().split()
        assert call(bus, "GetSessionByPID", "u", (first.pid,)) == path
        assert call(bus, "GetSessionByPID", "u", (int(pid),)) == path
        refuses(DENIED, bus, "TakeControl", "b", (False,), path, LOGIN + ".Session")
        collision, _ = launch("duplicate", 10)
        assert collision.wait(timeout=5) != 0
        second, two = launch("two", 9, path)
        wait_for(lambda: two.exists() and two.stat().st_size)
        other_pid, other = two.read_text().split()
        assert path != other
        subprocess.run([ROOT / "test-native-registry-client", "outside"],
                       check=True, timeout=4)
        assert call(bus, "GetSessionByPID", "u", (int(other_pid),)) == other
        rows = call(bus, "ListSessions")
        assert {row[4] for row in rows} == {path, other}
        assert all(row[1] == os.getuid() and row[3] == "seat0" for row in rows)
        stop(first)
        wait_for(lambda: len(call(bus, "ListSessions")) == 1)
        refuses(LOGIN + ".NoSuchSession", bus, "GetSession", "s", (path.split("/")[-1],))
        assert call(bus, "GetSessionByPID", "u", (second.pid,)) == other
        stop(second)
        wait_for(lambda: not call(bus, "ListSessions"))
        assert daemon.poll() is None
        assert not bus.name_has_owner("org.freedesktop.ConsoleKit")
        third, marker = launch("owner-loss", 10)
        wait_for(lambda: marker.exists() and marker.stat().st_size)
        assert marker.read_text().split()[1] != path
        stop(daemon)
        third.wait(timeout=6)
        assert not list(marker.parent.glob("bsd3-session.*"))
        print("PASS: native registry, two same-UID Dinit logins, PID isolation, "
              "nested reapers, SDK, simulated devices, logout and daemon loss")
    finally:
        for child in children:
            stop(child)


if __name__ == "__main__":
    if sys.argv[1:] == ["service"]:
        service()
    else:
        assert os.getuid() != 0 and ADDRESS.startswith("unix:path=")
        with tempfile.TemporaryDirectory(prefix="bsd3-registry-") as directory:
            env = dict(os.environ, LD_PRELOAD=str(ROOT / "native-clock.so"))
            server = subprocess.Popen([ROOT / "bsddd-native-lab", "--private-lab"], env=env)
            try:
                run(Path(directory), server)
            finally:
                stop(server)
