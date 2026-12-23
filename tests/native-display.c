/* SPDX-License-Identifier: BSD-2-Clause */
#include <sys/types.h>
#include <sys/procctl.h>
#include <sys/wait.h>
#include <pwd.h>
#include <grp.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "native-registry.h"
#include "native-display.h"
#include "bsd3/sd-login.h"
#ifdef BSD3_GSM_SYSTEM_CLASS
#include "gnome49-system.h"
#endif

#ifdef BSD3_GSM_SYSTEM_CLASS
static void
prepared(GsmSystem *system, gboolean success, gpointer data)
{
	(void)system;
	g_assert_true(success);
	*(gboolean *)data = TRUE;
}

static void
shutdown_client(void)
{
	g_autoptr(GError) error = NULL;
	g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
	g_assert_no_error(error);
	GsmSystem *system = gsm_bsd3_system_new_for_connection(bus, 829, &error);
	g_assert_no_error(error);
	gboolean ready = FALSE;
	g_signal_connect(system, "shutdown-prepared", G_CALLBACK(prepared), &ready);
	gsm_system_prepare_shutdown(system, TRUE);
	while (!ready)
		g_main_context_iteration(NULL, TRUE);
	gsm_system_complete_shutdown(system);
	g_object_unref(system);
}
#endif

static void
client(const char *id, gboolean greeter)
{
	g_autofree char *found = NULL, *klass = NULL;
	g_autoptr(GError) error = NULL;
	g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
	g_assert_no_error(error);
	g_assert_cmpint(procctl(P_PID, getpid(), PROC_REAP_ACQUIRE, NULL), ==, 0);
	g_assert_null(g_dbus_connection_call_sync(bus, BSD3_LAB_NAME, BSD3_LAB_ROOT,
	    BSD3_LAB_IFACE, "OpenDisplay", g_variant_new("(uub)", getuid(), 11, FALSE),
	    NULL, 0, 3000, NULL, &error));
	g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED);
	g_clear_error(&error);
	g_assert_cmpint(sd_pid_get_session(0, &found), ==, 0);
	g_assert_cmpstr(found, ==, id);
	g_assert_cmpint(sd_session_get_class(NULL, &klass), ==, 0);
	g_assert_cmpstr(klass, ==, greeter ? "greeter" : "user");
	g_assert_cmpint(sd_session_is_active(NULL), ==, !greeter);
#ifdef BSD3_GSM_SYSTEM_CLASS
	GsmSystem *system = gsm_bsd3_system_new_for_connection(bus, 829, &error);
	g_assert_no_error(error);
	g_assert_nonnull(system);
	gboolean active;
	g_object_get(system, "active", &active, NULL);
	g_assert_cmpint(active, ==, !greeter);

#endif
	g_autofree char *path = g_strconcat(BSD3_LAB_ROOT "/session/", id, NULL);
	g_autoptr(GVariant) result = g_dbus_connection_call_sync(bus, BSD3_LAB_NAME,
	    path, "org.freedesktop.login1.Session", "TakeControl",
	    g_variant_new("(b)", FALSE), NULL, 0, 3000, NULL, &error);
	if (greeter)
		g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED);
	else {
		g_assert_no_error(error);
		g_autoptr(GVariant) switched = g_dbus_connection_call_sync(bus,
		    BSD3_LAB_NAME, BSD3_LAB_ROOT "/seat/seat0",
		    "org.freedesktop.login1.Seat", "SwitchTo",
		    g_variant_new("(u)", 2), NULL, 0, 3000, NULL, &error);
		g_assert_no_error(error);
		g_assert_nonnull(switched);
		for (int expected = 0; expected <= 1; expected++) {
			gint64 until = g_get_monotonic_time() + 3 * G_USEC_PER_SEC;
			do {
				g_main_context_iteration(NULL, FALSE);
#ifdef BSD3_GSM_SYSTEM_CLASS
				g_object_get(system, "active", &active, NULL);
				if (active == expected)
					break;
#else
				if (sd_session_is_active(NULL) == expected)
					break;
#endif
				g_usleep(10000);
			} while (g_get_monotonic_time() < until);
#ifdef BSD3_GSM_SYSTEM_CLASS
			g_assert_cmpint(active, ==, expected);
#endif
			g_assert_cmpint(sd_session_is_active(NULL), ==, expected);
		}
	}
#ifdef BSD3_GSM_SYSTEM_CLASS
	g_object_unref(system);
#endif
}

int
main(int argc, char **argv)
{
	g_assert_cmpint(argc, ==, 4);
	gboolean greeter = !strcmp(argv[1], "gdm");
	if (getuid()) {
#ifdef BSD3_GSM_SYSTEM_CLASS
		if (!strcmp(argv[3], "shutdown")) {
			shutdown_client();
			return (0);
		}
#endif
		client(argv[3], greeter);
		return (0);
	}
	struct passwd *pw = getpwnam(argv[1]);
	g_assert_nonnull(pw);
	uid_t uid = pw->pw_uid;
	gid_t gid = pw->pw_gid;
	g_autoptr(GError) error = NULL;
	g_autofree char *id = NULL;
	g_autoptr(GDBusConnection) owner = bsd3_open_native_display(uid,
	    greeter ? "gdm-launch-environment" : "gdm-password", -1,
	    greeter ? 9 : 10, argv[2], &id, &error);
	g_assert_no_error(error);
	g_assert_nonnull(owner);
	g_assert_cmpint(bsd3_native_greeter_at(9), ==, greeter ? 1 : 0);
	g_assert_cmpint(bsd3_native_greeter_at(10), ==, greeter ? 0 : -EBUSY);
	gboolean power = !strcmp(argv[3], "power");
	gboolean shutdown = !strcmp(argv[3], "shutdown");
	pid_t pid = fork();
	g_assert_cmpint(pid, >=, 0);
	if (!pid) {
		if (((power || shutdown) ? initgroups(argv[1], gid) : setgroups(1, &gid)) ||
		    setgid(gid) || setuid(uid))
			_exit(1);
		if (power)
			execl("/usr/local/bin/python3.12", "python3.12", "-I",
			    "power.py", "client", id, (char *)NULL);
		else
			execl(argv[0], argv[0], argv[1], argv[2],
			    shutdown ? "shutdown" : id, (char *)NULL);
		_exit(127);
	}
	int status;
	g_assert_cmpint(waitpid(pid, &status, 0), ==, pid);
	g_assert_cmpint(status, ==, 0);
	g_assert_true(g_dbus_connection_close_sync(owner, NULL, &error));
	return (0);
}
