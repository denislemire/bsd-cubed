/* SPDX-License-Identifier: BSD-2-Clause */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/consio.h>
#include <sys/procctl.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "bsd3/greeter-session.h"
#include "native-display.h"
#include "native-registry.h"

GDBusConnection *
bsd3_open_native_display(uid_t uid, const char *service, int fd, unsigned vt,
    const char *runtime, char **session, GError **error)
{
	g_autoptr(GDBusConnection) bus = NULL;
	g_autoptr(GVariant) reply = NULL, owner = NULL, credentials = NULL;
	g_autofree char *address = NULL;
	struct stat st;
	const char *id, *unique;
	guint daemon_uid;
	gboolean greeter = !g_strcmp0(service, "gdm-launch-environment");
	if (getuid() || geteuid() || !uid || uid == (uid_t)-1 || !session ||
	    !vt || vt > 32 || (!greeter && g_strcmp0(service, "gdm-password") &&
	    g_strcmp0(service, "gdm-fingerprint")))
		goto invalid;
#ifndef BSD3_NATIVE_TEST
	int index;
	struct passwd *pw = getpwuid(uid);
	char path[256];
	if (!pw || greeter != !strcmp(pw->pw_name, "gdm") ||
	    snprintf(path, sizeof(path), "/var/run/xdg/%s", pw->pw_name) >=
	    (int)sizeof(path) || g_strcmp0(path, runtime) ||
	    fstat(fd, &st) || !S_ISCHR(st.st_mode) ||
	    ioctl(fd, VT_GETINDEX, &index) || index != (int)vt)
		goto invalid;
	/* Never follow a root worker's inherited bus override. */
	if (g_getenv("DBUS_SYSTEM_BUS_ADDRESS"))
		goto invalid;
#else
	(void)fd;
#endif
	if (!runtime || lstat(runtime, &st) || !S_ISDIR(st.st_mode) ||
	    st.st_uid != uid || (st.st_mode & 07777) != 0700)
		goto invalid;
	address = g_dbus_address_get_for_bus_sync(BSD3_NATIVE_BUS, NULL, error);
	if (!address)
		return (NULL);
	bus = g_dbus_connection_new_for_address_sync(address,
	    G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
	    G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION, NULL, NULL, error);
	if (!bus)
		return (NULL);
	owner = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
	    "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner",
	    g_variant_new("(s)", BSD3_LAB_NAME), G_VARIANT_TYPE("(s)"),
	    G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, error);
	if (!owner)
		return (NULL);
	g_variant_get(owner, "(&s)", &unique);
	credentials = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
	    "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetConnectionUnixUser",
	    g_variant_new("(s)", unique), G_VARIANT_TYPE("(u)"),
	    G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, error);
	if (!credentials)
		return (NULL);
	g_variant_get(credentials, "(u)", &daemon_uid);
	if (daemon_uid != 829 || procctl(P_PID, getpid(), PROC_REAP_ACQUIRE, NULL))
		goto invalid;
	reply = g_dbus_connection_call_sync(bus, unique, BSD3_LAB_ROOT,
	    BSD3_LAB_IFACE, "OpenDisplay", g_variant_new("(uub)", uid, vt, greeter),
	    G_VARIANT_TYPE("(so)"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, error);
	if (!reply) {
		procctl(P_PID, getpid(), PROC_REAP_RELEASE, NULL);
		return (NULL);
	}
	g_variant_get_child(reply, 0, "&s", &id);
	*session = g_strdup(id);
	return (g_steal_pointer(&bus));
invalid:
	g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
	    "Expected a root GDM worker, PAM runtime directory and local VT");
	return (NULL);
}

/* The display manager calls this only after authenticating the user.
 * Confirm an already foreground login. Cross-VT activation is separate. */
static gboolean
display_request(GDBusConnection *bus, const char *id, const char *method,
    GCancellable *cancel, GError **error)
{
	if (getuid() || geteuid() || !G_IS_DBUS_CONNECTION(bus) ||
	    !id || !*id || !g_dbus_is_unique_name(g_dbus_connection_get_unique_name(bus))) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
		    "Expected a root display manager and an existing session");
		return (FALSE);
	}
	g_autoptr(GVariant) result = g_dbus_connection_call_sync(bus,
	    BSD3_LAB_NAME, BSD3_LAB_ROOT, BSD3_LAB_IFACE, method,
	    g_variant_new("(s)", id), G_VARIANT_TYPE_UNIT,
	    G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, cancel, error);
	return (result != NULL);
}

gboolean
bsd3_unlock_display_session(GDBusConnection *bus, const char *id, GError **error)
{
	return (display_request(bus, id, "UnlockActive", NULL, error));
}

gboolean
bsd3_activate_display_session(GDBusConnection *bus, const char *seat,
    const char *id, GCancellable *cancel, GError **error)
{
	if (g_strcmp0(seat, "seat0")) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		    "Only the local seat is supported");
		return (FALSE);
	}
	return (display_request(bus, id, "ConfirmActive", cancel, error));
}
