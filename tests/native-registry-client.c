/* SPDX-License-Identifier: BSD-2-Clause */
#include <sys/types.h>
#include <sys/procctl.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "bsd3/sd-login.h"
#include "native-registry.h"

static void
check(const char *id)
{
	g_autofree char *found = NULL, *seat = NULL, *state = NULL, *tty = NULL;
	g_autofree char *type = NULL, *klass = NULL, *service = NULL;
	g_autofree char *active = NULL, *display = NULL;
	g_auto(GStrv) sessions = NULL;
	uid_t uid;
	unsigned vt;
	unsigned expected = atoi(getenv("BSD3_LAB_VT"));
	g_assert_cmpint(sd_pid_get_session(0, &found), ==, 0);
	g_assert_cmpstr(found, ==, id);
	g_assert_cmpint(sd_session_get_uid(NULL, &uid), ==, 0);
	g_assert_cmpuint(uid, ==, getuid());
	g_assert_cmpint(sd_session_get_vt(id, &vt), ==, 0);
	g_assert_cmpuint(vt, ==, expected);
	g_assert_cmpint(sd_session_get_seat(id, &seat), ==, 0);
	g_assert_cmpstr(seat, ==, "seat0");
	g_assert_cmpint(sd_session_get_tty(id, &tty), ==, 0);
	g_assert_cmpstr(tty, ==, vt == 10 ? "ttyv9" : "ttyv8");
	g_assert_cmpint(sd_session_get_type(id, &type), ==, 0);
	g_assert_cmpstr(type, ==, "wayland");
	g_assert_cmpint(sd_session_get_class(id, &klass), ==, 0);
	g_assert_cmpstr(klass, ==, "user");
	g_assert_cmpint(sd_session_get_service(id, &service), ==, 0);
	g_assert_cmpstr(service, ==, "bsd3-native-lab");
	g_assert_cmpint(sd_session_get_state(id, &state), ==, 0);
	g_assert_cmpstr(state, ==, vt == 10 ? "active" : "online");
	g_assert_cmpint(sd_session_is_active(id), ==, vt == 10);
	g_assert_cmpint(bsd3_native_active_user(getpid(), uid), ==, vt == 10);
	g_assert_false(bsd3_native_active_user(getpid(), uid + 1));
	g_assert_false(bsd3_native_active_user(0, uid));
	g_assert_false(bsd3_native_active_user(1, uid));
	g_assert_cmpint(sd_session_is_remote(id), ==, 0);
	g_assert_cmpint(sd_session_is_active("forged"), ==, -ENXIO);
	g_assert_cmpint(bsd3_seat_can_graphical(seat), ==, 0);
	g_assert_cmpint(bsd3_seat_get_active_session(seat, &active), ==, 0);
	g_assert_cmpint(sd_uid_get_display(uid, &display), ==, 0);
	g_assert_cmpstr(display, ==, active);
	g_assert_cmpint(sd_uid_get_sessions(uid, 1, &sessions), ==, 1);
	g_assert_cmpstr(sessions[0], ==, active);
	g_assert_null(sessions[1]);
	g_assert_cmpint(sd_uid_get_sessions(uid + 1, 0, NULL), ==, 0);
	g_assert_cmpint(sd_get_sessions(NULL), ==, vt == 10 ? 1 : 2);
}

int
main(int argc, char **argv)
{
	g_assert_cmpint(argc, ==, 2);
	if (!strcmp(argv[1], "outside")) {
		char *id = NULL;
		g_assert_cmpint(sd_pid_get_session(0, &id), ==, -ENODATA);
		g_assert_null(id);
		return (0);
	}
	g_assert_cmpint(setsid(), >, 0);
	g_assert_cmpint(procctl(P_PID, getpid(), PROC_REAP_ACQUIRE, NULL), ==, 0);
	pid_t child = fork();
	g_assert_cmpint(child, >=, 0);
	if (child == 0) {
		check(argv[1]); /* Traverse the nested reaper and Dinit. */
		return (0);
	}
	int status;
	g_assert_cmpint(waitpid(child, &status, 0), ==, child);
	g_assert_true(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	check(argv[1]);
	g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
	g_autoptr(GError) error = NULL;
	g_autoptr(GVariant) reply = g_dbus_connection_call_sync(bus, BSD3_LAB_NAME,
	    BSD3_LAB_ROOT, BSD3_LAB_IFACE, "Register", g_variant_new("(u)", 12U),
	    G_VARIANT_TYPE("(so)"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, &error);
	g_assert_null(reply);
	g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED);
	g_print("PASS: native SDK across setsid and nested reaper, nested registration refused\n");
	return (0);
}
