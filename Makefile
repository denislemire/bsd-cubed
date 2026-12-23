# SPDX-License-Identifier: BSD-2-Clause
# Portable make syntax: works with FreeBSD make and GNU make.
PREFIX ?= /usr/local
LOCALBASE ?= /usr/local
CC ?= cc
AR ?= ar
PKG_CONFIG ?= pkg-config
PYTHON ?= $$(command -v python3 || command -v python3.12)
CFLAGS ?= -O2
BSD3_CFLAGS = -std=c11 -Wall -Wextra -Werror
BSD3_CPPFLAGS = -Iinclude `$(PKG_CONFIG) --cflags gio-unix-2.0`
BSD3_LIBS = `$(PKG_CONFIG) --libs gio-unix-2.0`
INSTALL ?= install
DINIT ?= $(LOCALBASE)/sbin/dinit
DINITCTL ?= $(LOCALBASE)/sbin/dinitctl

all: bsddd bsd3ctl bsd3-vt-guard bsd3-session bsd3-sddm-session libbsd3-login.a bsd3-login.pc

# Explicit target; the 0.2 FreeBSD port enables this SDK by default.
user-session: bsd3-user-session libbsd3-user-session.a bsd3-user-session.pc bsd3-bus-ready bsd3-session-initialized

bsd3-bus-ready: src/bus-ready.c libbsd3-user-session.a
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ src/bus-ready.c libbsd3-user-session.a $(BSD3_LIBS) -pthread

bsd3-session-initialized: src/session-initialized.c
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ src/session-initialized.c $(BSD3_LIBS)

test-bus-ready-client: tests/bus-ready-client.c
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ tests/bus-ready-client.c $(BSD3_LIBS)

test-bus-ready: user-session test-bus-ready-client
	dbus-run-session --config-file=tests/dbus.conf -- $(PYTHON) tests/test-bus-ready.py

bsd3-user-session: src/user-session.c src/supervisor.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) -DBSD3_DINIT='"$(DINIT)"' -DBSD3_DINITCTL='"$(DINITCTL)"' $(LDFLAGS) -o $@ src/user-session.c

user-session-api.o: src/user-session-api.c include/bsd3/user-session.h
	$(CC) $(CPPFLAGS) -Iinclude $(CFLAGS) $(BSD3_CFLAGS) -pthread -fPIC -DBSD3_DINITCTL='"$(DINITCTL)"' -c src/user-session-api.c -o $@

libbsd3-user-session.a: user-session-api.o
	$(AR) rcs $@ user-session-api.o

bsd3-user-session.pc: packaging/bsd3-user-session.pc.in Makefile FORCE
	sed 's|@PREFIX@|$(PREFIX)|g' packaging/bsd3-user-session.pc.in > $@

test-user-session-client: tests/user-session-client.c libbsd3-user-session.a
	$(CC) $(CPPFLAGS) -Iinclude $(CFLAGS) $(BSD3_CFLAGS) -pthread $(LDFLAGS) -o $@ tests/user-session-client.c libbsd3-user-session.a

test-user-session: user-session test-user-session-client
	$(PYTHON) tests/test-user-session.py --dinitctl $(DINITCTL)

install-user-session: user-session
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PREFIX)/lib $(DESTDIR)$(PREFIX)/include/bsd3 $(DESTDIR)$(PREFIX)/libdata/pkgconfig $(DESTDIR)$(PREFIX)/share/man/man1
	$(INSTALL) -m 755 bsd3-user-session $(DESTDIR)$(PREFIX)/bin/bsd3-user-session
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/libexec
	$(INSTALL) -m 755 bsd3-bus-ready bsd3-session-initialized $(DESTDIR)$(PREFIX)/libexec/
	$(INSTALL) -m 644 libbsd3-user-session.a $(DESTDIR)$(PREFIX)/lib/libbsd3-user-session.a
	$(INSTALL) -m 644 include/bsd3/user-session.h $(DESTDIR)$(PREFIX)/include/bsd3/user-session.h
	$(INSTALL) -m 644 bsd3-user-session.pc $(DESTDIR)$(PREFIX)/libdata/pkgconfig/bsd3-user-session.pc
	$(INSTALL) -m 644 man/bsd3-user-session.1 $(DESTDIR)$(PREFIX)/share/man/man1/bsd3-user-session.1
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/share/bsd-cubed/gnome49
	$(INSTALL) -m 644 src/gnome49-system.c src/gnome49-system.h $(DESTDIR)$(PREFIX)/share/bsd-cubed/gnome49/
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/share/bsd-cubed/gnome49/services
	sed 's|@PREFIX@|$(PREFIX)|g; s|@LOCALBASE@|$(LOCALBASE)|g' packaging/gnome49/gnome-session.in > $(DESTDIR)$(PREFIX)/libexec/bsd3-gnome49-session
	chmod 755 $(DESTDIR)$(PREFIX)/libexec/bsd3-gnome49-session
	set -e; for source in packaging/gnome49/services/*.in; do \
		name=$${source##*/}; name=$${name%.in}; \
		out="$(DESTDIR)$(PREFIX)/share/bsd-cubed/gnome49/services/$$name"; \
		sed 's|@PREFIX@|$(PREFIX)|g; s|@LOCALBASE@|$(LOCALBASE)|g' "$$source" > "$$out"; \
		chmod 644 "$$out"; \
	done

login.o: src/login.c src/discovery.h src/seat-name.h include/bsd3/sd-login.h
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) -fPIC -c src/login.c -o $@

greeter-session.o: src/greeter-session.c include/bsd3/greeter-session.h
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) -fPIC -c src/greeter-session.c -o $@

vt.o: src/vt.c include/bsd3/vt.h
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) -fPIC -c src/vt.c -o $@

libbsd3-login.a: login.o greeter-session.o vt.o
	$(AR) rcs $@ login.o greeter-session.o vt.o

power-auth.o: src/power-auth.c src/power-auth.h
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(BSD3_CFLAGS) -c src/power-auth.c -o $@

src/login1.inc: src/login1.xml
	sed 's/\\/\\\\/g; s/"/\\"/g; s/^/"/; s/$$/\\n"/' src/login1.xml > $@.tmp
	mv $@.tmp $@

DAEMON_DEPS = src/login1.inc src/bsddd.c src/discovery.h src/ck-owner.h src/control.c src/bus-credentials.c src/device-allow.c src/peer-cred.c src/hardening.h src/control.h src/power.c src/power.h src/power-auth.c src/power-auth.h src/seats.c src/seats.h src/seat-name.h libbsd3-login.a power-auth.o
DAEMON_SRC = src/bsddd.c src/device-allow.c src/peer-cred.c src/control.c src/bus-credentials.c src/power.c src/seats.c libbsd3-login.a power-auth.o
DAEMON_CC = $(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS)
BSDDD_UID ?= 829
BSDDD_GID ?= 829
SEATD_IDS = -DBSD3_UID=$(BSDDD_UID) -DBSD3_GID=$(BSDDD_GID)
SEATD_CC = $(DAEMON_CC) $(SEATD_IDS) -DBSD3_SEATD -Isrc `$(PKG_CONFIG) --cflags libseat`

bsddd: $(DAEMON_DEPS)
	$(DAEMON_CC) -o $@ $(DAEMON_SRC) $(BSD3_LIBS)

# The FreeBSD port ships both paths. rc selects one at startup.
seatd: bsd3-seatd-launch bsddd-seatd

install-seatd: seatd
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/libexec
	$(INSTALL) -m 555 bsd3-seatd-launch bsddd-seatd $(DESTDIR)$(PREFIX)/libexec/

bsd3-seatd-launch: src/seatd-launch.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(SEATD_IDS) -DBSD3_SEATD_DAEMON='"$(PREFIX)/libexec/bsddd-seatd"' $(LDFLAGS) -o $@ src/seatd-launch.c

bsddd-seatd: $(DAEMON_DEPS) src/seatd.h src/seatd.c src/seatd-freebsd.c
	$(SEATD_CC) -o $@ $(DAEMON_SRC) src/seatd.c src/seatd-freebsd.c $(BSD3_LIBS) `$(PKG_CONFIG) --libs libseat`

mock-bsddd-seatd: $(DAEMON_DEPS) src/seatd.h src/seatd.c tests/mock-seatd.c
	$(SEATD_CC) -o $@ $(DAEMON_SRC) src/seatd.c tests/mock-seatd.c $(BSD3_LIBS)

seatd-smoke: src/seatd.c src/seatd.h src/hardening.h src/device-allow.c tests/seatd-smoke.c
	$(SEATD_CC) -o $@ src/seatd.c src/device-allow.c tests/seatd-smoke.c $(BSD3_LIBS) `$(PKG_CONFIG) --libs libseat`

test-seatd: bsd3-seatd-launch seatd-smoke bsddd-seatd mock-bsddd-seatd mock-ck test-login hardening-preload.so system-bus-path
	sh tests/seatd-rc.sh
	dbus-run-session --config-file=tests/dbus.conf -- sh tests/run-seatd.sh

bsd3ctl: src/bsd3ctl.c
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ src/bsd3ctl.c $(BSD3_LIBS)

bsd3-vt-guard: src/vt-guard.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ src/vt-guard.c

bsd3-session: src/session.c src/supervisor.h src/ck-owner.h
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ src/session.c $(BSD3_LIBS)

bsd3-sddm-session: packaging/bsd3-sddm-session.in Makefile FORCE
	sed 's|@PREFIX@|$(PREFIX)|g; s|@LOCALBASE@|$(LOCALBASE)|g' packaging/bsd3-sddm-session.in > $@

mock-ck: tests/mock-ck.c
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ tests/mock-ck.c $(BSD3_LIBS)

test-login: tests/test-login.c src/ck-owner.h src/supervisor.h libbsd3-login.a power-auth.o
	$(CC) $(CPPFLAGS) -Isrc $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ tests/test-login.c libbsd3-login.a power-auth.o $(BSD3_LIBS)

test-hardening: tests/test-hardening.c src/device-allow.c src/peer-cred.c src/hardening.h
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) -Isrc $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ tests/test-hardening.c src/device-allow.c src/peer-cred.c $(BSD3_LIBS)

hardening-preload.so: tests/hardening-preload.c
	$(CC) -shared -fPIC $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ tests/hardening-preload.c

system-bus-path: tests/system-bus-path.c
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ tests/system-bus-path.c $(BSD3_LIBS)

test: all mock-ck test-login test-hardening hardening-preload.so system-bus-path
	dbus-run-session --config-file=tests/dbus.conf -- sh tests/run.sh

check: test test-user-session test-bus-ready test-power-channel

FORCE:

bsd3-login.pc: packaging/bsd3-login.pc.in Makefile FORCE
	sed 's|@PREFIX@|$(PREFIX)|g' packaging/bsd3-login.pc.in > $@

install: all
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/sbin $(DESTDIR)$(PREFIX)/lib $(DESTDIR)$(PREFIX)/include/bsd3 $(DESTDIR)$(PREFIX)/share/man/man8 $(DESTDIR)$(PREFIX)/libdata/pkgconfig
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PREFIX)/libexec $(DESTDIR)$(PREFIX)/share/examples/bsd-cubed $(DESTDIR)$(PREFIX)/share/man/man1
	$(INSTALL) -m 755 bsd3ctl $(DESTDIR)$(PREFIX)/bin/bsd3ctl
	$(INSTALL) -m 644 man/bsd3ctl.1 $(DESTDIR)$(PREFIX)/share/man/man1/bsd3ctl.1
	$(INSTALL) -m 755 bsd3-session $(DESTDIR)$(PREFIX)/bin/bsd3-session
	$(INSTALL) -m 755 bsd3-sddm-session $(DESTDIR)$(PREFIX)/libexec/bsd3-sddm-session
	sed 's|@PREFIX@|$(PREFIX)|g' packaging/sddm-wayland.conf.in > $(DESTDIR)$(PREFIX)/share/examples/bsd-cubed/sddm-wayland.conf
	chmod 644 $(DESTDIR)$(PREFIX)/share/examples/bsd-cubed/sddm-wayland.conf
	$(INSTALL) -m 755 bsd3-vt-guard $(DESTDIR)$(PREFIX)/sbin/bsd3-vt-guard
	$(INSTALL) -m 755 bsddd $(DESTDIR)$(PREFIX)/sbin/bsddd
	$(INSTALL) -m 644 bsd3-login.pc $(DESTDIR)$(PREFIX)/libdata/pkgconfig/bsd3-login.pc
	$(INSTALL) -m 644 libbsd3-login.a $(DESTDIR)$(PREFIX)/lib/libbsd3-login.a
	$(INSTALL) -m 644 include/bsd3/greeter-session.h include/bsd3/vt.h $(DESTDIR)$(PREFIX)/include/bsd3/
	$(INSTALL) -m 644 include/bsd3/sd-login.h $(DESTDIR)$(PREFIX)/include/bsd3/sd-login.h
	$(INSTALL) -m 644 man/bsd3-session.1 $(DESTDIR)$(PREFIX)/share/man/man1/bsd3-session.1
	$(INSTALL) -m 644 man/bsd3-vt-guard.8 $(DESTDIR)$(PREFIX)/share/man/man8/bsd3-vt-guard.8
	$(INSTALL) -m 644 man/bsddd.8 $(DESTDIR)$(PREFIX)/share/man/man8/bsddd.8
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/share/polkit-1/actions $(DESTDIR)$(PREFIX)/share/polkit-1/rules.d
	$(INSTALL) -m 644 packaging/polkit/org.bsd3.login1.policy $(DESTDIR)$(PREFIX)/share/polkit-1/actions/org.bsd3.login1.policy
	$(INSTALL) -m 644 packaging/polkit/org.bsd3.login1.rules $(DESTDIR)$(PREFIX)/share/polkit-1/rules.d/org.bsd3.login1.rules

clean:
	rm -f src/native-login1.inc src/native-login1.inc.tmp bsddd-native-power mock-bsddd-power bsd3-power-launch native-power-channel-test
	rm -f bsddd-native bsd3-native-active bsd3-native-launch display-login.o native-display.o native-return.o libbsd3-display-login.a test-native-return mock-bsddd-native test-native-display test-native-gsm
	rm -f native-clock.so native-reaper-probe native-login.o libbsd3-native-login.a test-native-registry-client bsddd-native-lab bsd3-native-user-session
	rm -f bsd3-seatd-launch seatd-smoke bsddd-seatd mock-bsddd-seatd src/login1.inc src/login1.inc.tmp bsddd bsd3ctl bsd3-vt-guard bsd3-session bsd3-sddm-session login.o greeter-session.o vt.o power-auth.o libbsd3-login.a mock-ck test-login bsd3-login.pc
	rm -f test-hardening hardening-preload.so system-bus-path
	rm -f bsd3-user-session user-session-api.o libbsd3-user-session.a bsd3-user-session.pc test-user-session-client bsd3-bus-ready bsd3-session-initialized test-bus-ready-client

# FreeBSD private-bus experiment. No ConsoleKit, system bus, power or hardware.
NATIVE_LAB_SRC = src/bsddd.c src/native-registry.c src/bus-credentials.c src/peer-cred.c src/seatd.c tests/mock-seatd.c
bsddd-native-lab: $(NATIVE_LAB_SRC) src/login1.inc src/native-registry.h src/seatd.h src/seats.h src/control.h src/hardening.h src/discovery.h
	$(SEATD_CC) -DBSD3_NATIVE_LAB -o $@ $(NATIVE_LAB_SRC) $(BSD3_LIBS) -lutil

bsd3-native-user-session: src/user-session.c src/native-supervisor.c src/native-registry.h src/supervisor.h
	$(DAEMON_CC) -DBSD3_NATIVE_LAB -DBSD3_DINIT='"$(DINIT)"' -DBSD3_DINITCTL='"$(DINITCTL)"' -o $@ src/user-session.c src/native-supervisor.c $(BSD3_LIBS)

native-clock.so: tests/native-clock.c
	$(CC) -shared -fPIC $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ tests/native-clock.c

test-native-registry: native-clock.so test-native-registry-client bsddd-native-lab bsd3-native-user-session
	dbus-run-session --config-file=tests/dbus.conf -- $(PYTHON) tests/test-native-registry.py

native-login.o: src/native-login.c src/native-registry.h include/bsd3/sd-login.h
	$(CC) $(CPPFLAGS) $(BSD3_CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) -DBSD3_NATIVE_LAB -fPIC -c src/native-login.c -o $@

libbsd3-native-login.a: native-login.o
	$(AR) rcs $@ native-login.o

test-native-registry-client: tests/native-registry-client.c libbsd3-native-login.a
	$(DAEMON_CC) -Isrc -o $@ tests/native-registry-client.c libbsd3-native-login.a $(BSD3_LIBS)

native-reaper-probe: tests/native-reaper-probe.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(LDFLAGS) -o $@ tests/native-reaper-probe.c -lutil

# Separate trusted enrollment build for an isolated boot environment.
NATIVE_COMMON = src/bsddd.c src/native-registry.c src/bus-credentials.c src/peer-cred.c src/seatd.c
NATIVE_HEADERS = src/native-login1.inc src/native-registry.h src/seatd.h src/seats.h src/control.h src/hardening.h src/discovery.h
NATIVE_FLAGS = -DBSD3_NATIVE_TRUSTED

bsddd-native: $(NATIVE_COMMON) $(NATIVE_HEADERS) src/device-allow.c src/seatd-freebsd.c
	$(SEATD_CC) $(NATIVE_FLAGS) -o $@ $(NATIVE_COMMON) src/device-allow.c src/seatd-freebsd.c $(BSD3_LIBS) -lutil `$(PKG_CONFIG) --libs libseat`

mock-bsddd-native: $(NATIVE_COMMON) $(NATIVE_HEADERS) tests/mock-seatd.c
	$(SEATD_CC) $(NATIVE_FLAGS) -DBSD3_NATIVE_TEST -o $@ $(NATIVE_COMMON) tests/mock-seatd.c $(BSD3_LIBS) -lutil

bsd3-native-launch: src/seatd-launch.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(SEATD_IDS) $(NATIVE_FLAGS) -DBSD3_SEATD_DAEMON='"$(PREFIX)/libexec/bsddd-native"' $(LDFLAGS) -o $@ src/seatd-launch.c

display-login.o: src/native-login.c src/native-registry.h include/bsd3/sd-login.h
	$(DAEMON_CC) $(NATIVE_FLAGS) -fPIC -c src/native-login.c -o $@

native-display.o: src/native-display.c src/native-display.h src/native-registry.h include/bsd3/greeter-session.h
	$(DAEMON_CC) $(NATIVE_FLAGS) -fPIC -c src/native-display.c -o $@

native-return.o: src/native-return.c src/native-display.h src/native-registry.h include/bsd3/vt.h
	$(DAEMON_CC) $(NATIVE_FLAGS) -fPIC -c src/native-return.c -o $@

libbsd3-display-login.a: display-login.o native-display.o native-return.o vt.o
	$(AR) rcs $@ display-login.o native-display.o native-return.o vt.o

bsd3-native-active: src/native-active.c display-login.o src/native-registry.h
	$(DAEMON_CC) $(NATIVE_FLAGS) -Isrc -o $@ src/native-active.c display-login.o $(BSD3_LIBS)

native-trial: bsddd-native bsd3-native-launch bsd3-native-active libbsd3-display-login.a

test-native-display: tests/native-display.c src/native-display.c src/native-login.c src/native-display.h src/native-registry.h
	$(DAEMON_CC) $(NATIVE_FLAGS) -DBSD3_NATIVE_TEST -Isrc -o $@ tests/native-display.c src/native-display.c src/native-login.c $(BSD3_LIBS)

# GSM_SOURCE points at a patched GNOME Session 51 tree configured in out/.
test-native-gsm: tests/native-display.c src/native-display.c src/native-login.c src/gnome49-system.c src/native-display.h src/native-registry.h
	test -f "$(GSM_SOURCE)/out/config.h"
	$(DAEMON_CC) $(NATIVE_FLAGS) -DBSD3_NATIVE_TEST -DBSD3_GSM_SYSTEM_CLASS -Isrc -I$(GSM_SOURCE)/out -I$(GSM_SOURCE)/gnome-session -Wno-unused-parameter -o $@ tests/native-display.c src/native-display.c src/native-login.c src/gnome49-system.c $(GSM_SOURCE)/gnome-session/gsm-system.c $(BSD3_LIBS)

# Native power is confined to separately built trial binaries.
src/native-login1.inc: src/login1.xml Makefile
	awk '/<method name="TakeControl">/ {print "    <signal name=\"Unlock\"/><method name=\"SetLockedHint\"><arg type=\"b\" direction=\"in\"/></method>"} {print}' src/login1.xml | sed 's/\\/\\\\/g; s/"/\\"/g; s/^/"/; s/$$/\\n"/' > $@.tmp
	mv $@.tmp $@

NATIVE_POWER = $(NATIVE_COMMON) src/native-power.c
POWER_HEADERS = $(NATIVE_HEADERS) src/native-power.h src/native-wake.h
POWER_FLAGS = $(NATIVE_FLAGS) -DBSD3_NATIVE_POWER

bsddd-native-power: $(NATIVE_POWER) $(POWER_HEADERS) src/device-allow.c src/seatd-freebsd.c
	$(SEATD_CC) $(POWER_FLAGS) -o $@ $(NATIVE_POWER) src/device-allow.c src/seatd-freebsd.c $(BSD3_LIBS) -lutil `$(PKG_CONFIG) --libs libseat`

mock-bsddd-power: $(NATIVE_POWER) $(POWER_HEADERS) tests/mock-seatd.c
	$(SEATD_CC) $(POWER_FLAGS) -DBSD3_NATIVE_TEST -o $@ $(NATIVE_POWER) tests/mock-seatd.c $(BSD3_LIBS) -lutil

bsd3-power-launch: src/seatd-launch.c src/native-broker.c src/native-power-channel.c src/native-power.h src/native-wake.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) $(SEATD_IDS) $(POWER_FLAGS) -DBSD3_POWER_LAUNCH -DBSD3_SEATD_DAEMON='"$(PREFIX)/libexec/bsddd-native-power"' $(LDFLAGS) -o $@ src/seatd-launch.c src/native-broker.c src/native-power-channel.c

native-power-trial: bsd3-power-launch bsddd-native-power

native-power-channel-test: tests/native-power-channel.c src/native-power-channel.c src/native-power.h src/native-wake.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BSD3_CFLAGS) -Isrc -DBSD3_POWER_LAUNCH $(LDFLAGS) -o $@ tests/native-power-channel.c src/native-power-channel.c

test-power-channel: native-power-channel-test
	./native-power-channel-test

test-native-return: tests/native-return.c src/native-return.c src/native-display.h src/native-registry.h include/bsd3/vt.h
	$(DAEMON_CC) $(NATIVE_FLAGS) -Isrc -o $@ tests/native-return.c $(BSD3_LIBS)

check-native-return: test-native-return
	./test-native-return
