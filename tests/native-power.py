# SPDX-License-Identifier: BSD-2-Clause
"""Private bus only. No real actuator or system bus access."""
import os
import pwd
import socket
import subprocess
import sys
import time

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

NAME = "org.freedesktop.login1"
ROOT = "/org/freedesktop/login1"
PK = "org.freedesktop.PolicyKit1"
DBusGMainLoop(set_as_default=True)


class Policy(dbus.service.Object):
    mode = "yes"

    @dbus.service.method(PK + ".Authority", in_signature="(sa{sv})sa{ss}us",
                         out_signature="(bba{ss})")
    def CheckAuthorization(self, subject, action, details, flags, cancel):
        assert subject[0] == "system-bus-name" and subject[1]["name"].startswith(":")
        assert action in ("org.bsd3.native.power", "org.bsd3.native.inhibit")
        assert not flags
        return (self.mode == "yes", self.mode == "challenge", {})

    @dbus.service.method("org.bsd3.Test", in_signature="s", out_signature="b")
    def Authenticate(self, session):
        registry = dbus.Interface(self.connection.get_object(NAME, ROOT),
                                  "org.bsd3.DisplayRegistry")
        try:
            registry.ConfirmActive(session)
            registry.UnlockActive(session)
        except dbus.DBusException as exc:
            assert exc.get_dbus_name() == "org.freedesktop.DBus.Error.AccessDenied"
            return False
        return True

    @dbus.service.method("org.bsd3.Test", in_signature="s", out_signature="")
    def Set(self, mode):
        self.mode = mode


def client(session):
    assert os.getuid()
    bus = dbus.SessionBus()
    manager = dbus.Interface(bus.get_object(NAME, ROOT), NAME + ".Manager")
    control = dbus.Interface(bus.get_object(NAME, ROOT + "/session/" + session),
                             NAME + ".Session")
    policy = dbus.Interface(bus.get_object(PK, "/org/freedesktop/PolicyKit1/Authority"),
                            "org.bsd3.Test")

    def denied(method, *args):
        try:
            method(*args)
        except dbus.DBusException as exc:
            assert exc.get_dbus_name() in (
                "org.freedesktop.DBus.Error.AccessDenied",
                "org.freedesktop.DBus.Error.Failed",
                "org.freedesktop.DBus.Error.NotSupported"), exc
            return
        raise AssertionError("unexpected grant")

    if os.getuid() != int(os.environ["SUDO_UID"]):
        assert manager.CanPowerOff() == "no"
        denied(manager.PowerOff, False)
        denied(manager.Inhibit, "shutdown", "test", "test", "delay")
        return
    for mode in ("no", "challenge"):
        policy.Set(mode)
        assert manager.CanReboot() == "no"
        denied(manager.Reboot, True)
    policy.Set("yes")
    assert manager.CanReboot() == manager.CanPowerOff() == manager.CanSuspend() == "yes"
    assert manager.CanHibernate() == "na"
    denied(manager.Hibernate, False)
    denied(manager.Inhibit, "sleep:bogus", "test", "test", "delay")
    denied(control.SetLockedHint, True)
    control.TakeControl(False)
    unlocked = []
    control.connect_to_signal("Unlock", lambda: unlocked.append(True))
    assert not policy.Authenticate(session)
    control.SetLockedHint(True)
    registry = dbus.Interface(bus.get_object(NAME, ROOT), "org.bsd3.DisplayRegistry")
    denied(registry.UnlockActive, session)
    assert not policy.Authenticate("Session999")
    assert policy.Authenticate(session)
    assert not policy.Authenticate(session)
    ctx = GLib.MainContext.default()
    end = time.monotonic() + 2
    while not unlocked and time.monotonic() < end:
        ctx.iteration(False)
        time.sleep(.005)
    assert unlocked == [True]
    block = manager.Inhibit("shutdown:sleep", "test", "block", "block").take()
    denied(manager.PowerOff, False)
    denied(manager.Suspend, True)
    os.close(block)
    idle = manager.Inhibit("idle", "test", "idle", "block").take()
    denied(manager.Suspend, False)
    os.close(idle)
    # Without a fresh compositor lock hint no sleep command may be sent.
    denied(manager.Suspend, True)
    events = []
    loop = GLib.MainLoop()
    errors = []

    # The simulated VT never changes. Require an explicit activity cycle,
    # with DRM retained, even when the broker replies immediately.
    activity = []

    def take_input():
        fd, paused = control.TakeDevice(0, 1)
        with os.fdopen(fd.take(), "rb") as stream:
            assert not paused and stream.read(1) == b"T"

    def changed(interface, values, invalidated):
        if interface != NAME + ".Session" or "Active" not in values:
            return
        active = bool(values["Active"])
        assert values["State"] == ("active" if active else "online")
        if not active:
            assert not policy.Authenticate(session)
            if release:
                control.ReleaseDevice(0, 1)
                denied(control.TakeDevice, 0, 1)
        elif release:
            take_input()
        activity.append(active)

    drm, paused = control.TakeDevice(2, 1)
    assert not paused
    take_input()
    bus.add_signal_receiver(changed, "PropertiesChanged",
                            "org.freedesktop.DBus.Properties", NAME,
                            ROOT + "/session/" + session)

    def prepare(start, sleep):
        events.append((sleep, bool(start)))
        if start:
            if sleep:
                control.SetLockedHint(True)
            os.close(delay)

    manager.connect_to_signal("PrepareForShutdown", lambda v: prepare(v, False))
    manager.connect_to_signal("PrepareForSleep", lambda v: prepare(v, True))
    # First hold input until cancellation. Then the broker rejects one
    # dispatched sleep before two successful cycles on the same channel.
    for method, sleep, release, success in [
            (manager.Reboot, False, True, True),
            (manager.Suspend, True, False, False),
            (manager.Suspend, True, True, False),
            (manager.Suspend, True, True, True),
            (manager.Suspend, True, True, True),
            (manager.PowerOff, False, True, True)]:
        delay = manager.Inhibit("sleep" if sleep else "shutdown",
                                "test", "prepare", "delay").take()
        method(False, reply_handler=loop.quit,
               error_handler=lambda e: (errors.append(e), loop.quit()), timeout=8)
        loop.run()
        if not success:
            assert len(errors) == 1 and errors.pop().get_dbus_name() == (
                "org.freedesktop.DBus.Error.Failed")
        assert not errors, errors
        if sleep:
            assert manager.CanSuspend() == manager.CanReboot() == manager.CanPowerOff() == "yes"
    assert activity == [False, True] * 4, activity
    assert events == [(False, True)] + [(True, True), (True, False)] * 4 + [
        (False, True)], events
    control.ReleaseDevice(0, 1)
    control.ReleaseDevice(2, 1)
    os.close(drm.take())


def run():
    assert os.getuid() == 0
    parent, child = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
    account = pwd.getpwnam("_bsddd")
    daemon = os.fork()
    if not daemon:
        parent.close()
        os.dup2(child.fileno(), 4, inheritable=True)
        os.set_inheritable(4, True)
        os.setgroups([account.pw_gid])
        os.setgid(account.pw_gid)
        os.setuid(account.pw_uid)
        os.execl("./mock-bsddd-power", "mock-bsddd-power", "--private-lab")
    child.close()
    parent.send(b"\x07")
    commands = []
    bus = dbus.SessionBus()
    owner = dbus.service.BusName(PK, bus=bus)
    gdm = dbus.service.BusName("org.gnome.DisplayManager", bus=bus)
    policy = Policy(owner, "/org/freedesktop/PolicyKit1/Authority")
    ctx = GLib.MainContext.default()
    try:
        subprocess.run(["gdbus", "wait", "--session", "--timeout", "5", NAME], check=True)
        parent.setblocking(False)
        runs = [("./test-native-display", user, "power")
                for user in ("gdm", "nobody", os.environ["SUDO_USER"])]
        expected = [2, 4, 4, 4, 1]
        if os.path.exists("./test-native-gsm"):
            runs.append(("./test-native-gsm", os.environ["SUDO_USER"], "shutdown"))
            expected.append(2)
        for binary, user, mode in runs:
            proc = subprocess.Popen([binary, user, os.path.abspath(user), mode])
            end = time.monotonic() + 20
            while proc.poll() is None:
                assert time.monotonic() < end
                ctx.iteration(False)
                try:
                    cmd = parent.recv(4)
                    assert len(cmd) == 1
                    commands.append(cmd[0])
                    parent.send(b"\x00" if commands == [2, 4] else b"\x01")
                except BlockingIOError:
                    pass
                time.sleep(.003)
            assert proc.returncode == 0
        assert commands == expected, commands
        # An unsolicited reply still tears down the private channel.
        parent.settimeout(2)
        parent.send(b"\x01")
        assert parent.recv(4) == b""
        manager = dbus.Interface(bus.get_object(NAME, ROOT), NAME + ".Manager")
        assert manager.CanSuspend() == manager.CanPowerOff() == manager.CanReboot() == "na"
        print("PASS native power authorization, inhibitors, lock, recovery and disconnect")
    finally:
        parent.close()
        os.kill(daemon, 15)
        os.waitpid(daemon, 0)


if __name__ == "__main__":
    if len(sys.argv) == 3:
        client(sys.argv[2])
    else:
        run()
