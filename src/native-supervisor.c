/* SPDX-License-Identifier: BSD-2-Clause */
#include <stdlib.h>
#include "native-registry.h"

static gboolean lost;

static void
owner_changed(GDBusConnection *bus, const char *sender, const char *path,
    const char *iface, const char *signal, GVariant *args, gpointer data)
{
	const char *old;
	(void)bus;
	(void)sender;
	(void)path;
	(void)iface;
	(void)signal;
	(void)data;
	g_variant_get_child(args, 1, "&s", &old);
	if (*old)
		lost = TRUE;
}

gboolean
bsd3_lab_lost(GDBusConnection *bus)
{
	g_main_context_iteration(NULL, FALSE);
	return (lost || g_dbus_connection_is_closed(bus));
}

/* Registration belongs to the reaper, never to a service it launches.
 * Hold the private bus connection until all descendants are gone. */
GDBusConnection *
bsd3_lab_register(char ***environment)
{
	const char *address = getenv("DBUS_SESSION_BUS_ADDRESS");
	const char *text = getenv("BSD3_LAB_VT");
	guint64 vt;
	const char *owner, *id;
	g_autoptr(GVariant) name = NULL;
	g_autoptr(GError) error = NULL;
	g_autoptr(GVariant) result = NULL;
	g_autoptr(GDBusConnection) bus = NULL;
	if (!address || !text ||
	    !g_ascii_string_to_unsigned(text, 10, 1, 32, &vt, NULL))
		return (NULL);
	bus = g_dbus_connection_new_for_address_sync(address,
	    G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
	    G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION, NULL, NULL, &error);
	if (bus) {
		g_dbus_connection_signal_subscribe(bus, "org.freedesktop.DBus",
		    "org.freedesktop.DBus", "NameOwnerChanged",
		    "/org/freedesktop/DBus", BSD3_LAB_NAME,
		    G_DBUS_SIGNAL_FLAGS_NONE, owner_changed, NULL, NULL);
		name = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
		    "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner",
		    g_variant_new("(s)", BSD3_LAB_NAME), G_VARIANT_TYPE("(s)"),
		    G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, &error);
	}
	if (name) {
		g_variant_get(name, "(&s)", &owner);
		result = g_dbus_connection_call_sync(bus, owner,
		    BSD3_LAB_ROOT, BSD3_LAB_IFACE, "Register",
		    g_variant_new("(u)", (guint)vt), G_VARIANT_TYPE("(so)"),
		    G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, &error);
	}
	if (!result) {
		g_printerr("Native lab registration failed: %s\n", error->message);
		return (NULL);
	}
	g_variant_get_child(result, 0, "&s", &id);
	/* No setenv after GLib starts its workers. Build the child environment
	 * before fork and keep the registration socket close-on-exec. */
	char **env = g_get_environ();
	env = g_environ_unsetenv(env, "XDG_SESSION_COOKIE");
	env = g_environ_setenv(env, "XDG_SESSION_ID", id, TRUE);
	env = g_environ_setenv(env, "XDG_SESSION_TYPE", "wayland", TRUE);
	env = g_environ_setenv(env, "XDG_SESSION_CLASS", "user", TRUE);
	env = g_environ_setenv(env, "XDG_SEAT", "seat0", TRUE);
	env = g_environ_setenv(env, "XDG_VTNR", text, TRUE);
	*environment = env;
	return (g_steal_pointer(&bus));
}
