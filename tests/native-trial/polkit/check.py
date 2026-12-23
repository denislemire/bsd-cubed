# SPDX-License-Identifier: BSD-2-Clause
"""Run only under the private trusted-display fixture."""
import os
import pwd
import subprocess
import sys
import time

import dbus

assert os.getuid() and os.environ["DBUS_SYSTEM_BUS_ADDRESS"] == os.environ["DBUS_SESSION_BUS_ADDRESS"]
login = "org.freedesktop.login1"
root = "/org/freedesktop/login1"
pk = "org.freedesktop.PolicyKit1"
bus = dbus.SystemBus()
manager = bus.get_object(login, root)
registry = dbus.Interface(manager, "org.bsd3.DisplayRegistry")
authority = dbus.Interface(bus.get_object(pk, "/org/freedesktop/PolicyKit1/Authority"),
                           pk + ".Authority")


def denied(name):
    try:
        registry.SessionForBusName(name)
    except dbus.DBusException as e:
        assert e.get_dbus_name() == "org.freedesktop.DBus.Error.AccessDenied", e
        return
    raise AssertionError("unexpected membership")


def check(expected):
    actions = ["org.bsd3.test.foreground", "org.bsd3.test.metadata"]
    if os.path.isfile("/usr/local/share/polkit-1/actions/org.freebsd.airwave.policy"):
        actions.extend(["org.freebsd.airwave.read", "org.freebsd.airwave.connect"])
    for action in actions:
        subject = ("system-bus-name", {"name": dbus.String(bus.get_unique_name())})
        result = authority.CheckAuthorization(subject, action, dbus.Dictionary({}, "ss"),
                                              dbus.UInt32(0), "")
        assert (bool(result[0]), bool(result[1])) == (expected, False), (action, result)
    result = subprocess.run([os.environ["PK_BUILD"] + "/programs/pkcheck", "--action-id",
                             "org.bsd3.test.foreground", "--process", str(os.getpid())],
                            capture_output=True, timeout=4)
    assert result.returncode == (0 if expected else 1), (expected, result)


def agent(session_id, expected):
    subject = ("unix-session", {"session-id": dbus.String(session_id)})
    path = dbus.ObjectPath("/org/bsd3/TestAgent")
    try:
        authority.RegisterAuthenticationAgent(subject, "C", path)
    except dbus.DBusException as error:
        assert not expected and error.get_dbus_name() == (
            "org.freedesktop.PolicyKit1.Error.Failed"), error
    else:
        authority.UnregisterAuthenticationAgent(subject, path)
        assert expected, "foreign agent registration accepted"


def wait_for(name):
    until = time.monotonic() + 5
    while not bus.name_has_owner(name):
        assert time.monotonic() < until, name
        time.sleep(.025)


if sys.argv[1] == "outside":
    wait_for("org.bsd3.TestActive")
    denied(bus.get_unique_name())
    active, _ = registry.SessionForBusName(bus.get_name_owner("org.bsd3.TestActive"))
    agent(active, False)
    check(False)
    bus.request_name("org.bsd3.TestOutside")
    wait_for("org.bsd3.TestChecked")
    sys.exit(0)
session = sys.argv[2]
denied(login)
denied(":999999.999999")
if pwd.getpwuid(os.getuid()).pw_name == "gdm":
    denied(bus.get_unique_name())
    check(False)
    print("PASS greeter refused")
    sys.exit(0)
assert registry.SessionForBusName(bus.get_unique_name()) == (session, os.getuid())
check(True)
agent("Session9999", False)
agent(session, True)
print("PASS agent registration restricted to own session")
bus.request_name("org.bsd3.TestActive")
wait_for("org.bsd3.TestOutside")
bus.request_name("org.bsd3.TestChecked")
print("PASS same UID outside the foreground login denied")
control = dbus.Interface(bus.get_object(login, root + "/session/" + session), login + ".Session")
control.TakeControl(False)
seat = dbus.Interface(bus.get_object(login, root + "/seat/seat0"), login + ".Seat")
seat.SwitchTo(2)
check(False)
time.sleep(1)
check(True)
print("PASS real Polkit active, inactive and restored on private bus")
